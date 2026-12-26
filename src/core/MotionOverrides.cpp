#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <span>
#include <stdexcept>
#include <vector>

#include <malloc.h>

#include <spdlog/spdlog.h>

#include "Addresses.hpp"
#include "EventBus.hpp"
#include "HookManager.hpp"
#include "Memory.hpp"
#include "Paths.hpp"
#include "sdk/Entity.hpp"
#include "sdk/MotFile.hpp"
#include "sdk/Offsets.hpp"

#include "MotionOverrides.hpp"

namespace nierfw::core::motion_override {
namespace {
struct Rule {
    std::optional<uint32_t> number; // another motion of the same character
    uintptr_t data{};               // or a loaded file
};
using Key = std::pair<std::string, uint32_t>; // motion name (lower case), entity handle (0 = any)

safetyhook::InlineHook* g_hook{};
std::shared_mutex g_mutex{}; // lookups come from worker threads
std::map<Key, Rule> g_rules{};
std::atomic<size_t> g_count{0}; // fast path: no rules
std::atomic<uint64_t> g_replaced{0};

std::mutex g_files_mutex{};
std::map<std::string, File> g_files{}; // by path + size + write time

constexpr uintmax_t MAX_FILE_SIZE = 64 * 1024 * 1024;

std::string lower(std::string s) {
    std::ranges::transform(s, s.begin(), [](char c) { return static_cast<char>(std::tolower(static_cast<unsigned char>(c))); });
    return s;
}

void set(const std::string& motion, uint32_t entity, Rule rule) {
    std::unique_lock _{g_mutex};
    g_rules.insert_or_assign(Key{lower(motion), entity}, rule);
    g_count = g_rules.size();
}

std::optional<Rule> find_rule(const std::string& name, uint32_t entity) {
    std::shared_lock _{g_mutex};
    if (entity != 0) {
        if (const auto it = g_rules.find(Key{name, entity}); it != g_rules.end()) {
            return it->second;
        }
    }
    const auto it = g_rules.find(Key{name, 0});
    return it != g_rules.end() ? std::optional{it->second} : std::nullopt;
}

// Mot* find(MotionUnit*, const char* number), nullptr if the character has no such motion.
uintptr_t motion_find_hook(uintptr_t unit, const char* number) {
    const auto find = g_hook->original<decltype(&motion_find_hook)>();
    const auto mot = find(unit, number);
    if (mot == 0 || g_count.load(std::memory_order_relaxed) == 0) {
        return mot;
    }
    const auto raw = mem::safe_read<std::array<char, sdk::offsets::MotData::name_size>>(mot + sdk::offsets::MotData::name);
    if (!raw) {
        return mot;
    }
    const auto entity = mem::safe_read<uintptr_t>(unit + sdk::offsets::MotionUnit::entity).value_or(0);
    const auto handle = entity != 0 ? sdk::Entity{entity}.handle().value_or(0) : 0;
    const auto rule = find_rule(lower(std::string{raw->data(), strnlen(raw->data(), raw->size())}), handle);
    if (!rule) {
        return mot;
    }
    auto replacement = rule->data;
    if (rule->number) {
        std::array<char, 8> text{};
        std::snprintf(text.data(), text.size(), "%04x", *rule->number);
        replacement = find(unit, text.data());
    }
    if (replacement == 0) {
        return mot; // the character doesn't have the replacement: keep the game's
    }
    ++g_replaced;
    return replacement;
}
} // namespace

File load(const std::filesystem::path& path) {
    std::error_code ec{};
    const auto size = std::filesystem::file_size(path, ec);
    if (ec) {
        throw std::runtime_error{"cannot open " + paths::to_utf8(path)};
    }
    if (size > MAX_FILE_SIZE) {
        throw std::runtime_error{"file too big: " + paths::to_utf8(path)};
    }
    const auto written = std::filesystem::last_write_time(path, ec).time_since_epoch().count();
    const auto key = paths::to_utf8(std::filesystem::absolute(path, ec)) + "|" + std::to_string(size) + "|" + std::to_string(written);

    std::scoped_lock _{g_files_mutex};
    if (const auto it = g_files.find(key); it != g_files.end()) {
        return it->second;
    }
    std::vector<uint8_t> bytes(static_cast<size_t>(size));
    std::ifstream in{path, std::ios::binary};
    if (!in.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()))) {
        throw std::runtime_error{"cannot read " + paths::to_utf8(path)};
    }
    std::string error{};
    const auto info = sdk::mot::parse(std::span{bytes}, &error);
    if (!info) {
        throw std::runtime_error{error + ": " + paths::to_utf8(path)};
    }
    auto* data = _aligned_malloc(bytes.size(), 16);
    if (data == nullptr) {
        throw std::runtime_error{"out of memory"};
    }
    std::memcpy(data, bytes.data(), bytes.size());
    const File file{reinterpret_cast<uintptr_t>(data), info->name, info->frames};
    g_files.emplace(key, file);
    spdlog::info("[Motion] loaded {} ({}, {} frames)", paths::to_utf8(path), file.name, file.frames);
    return file;
}

void set_number(const std::string& motion, uint32_t entity, uint32_t number) {
    set(motion, entity, Rule{number, 0});
}

void set_file(const std::string& motion, uint32_t entity, const File& file) {
    set(motion, entity, Rule{std::nullopt, file.data});
}

bool clear(const std::string& motion, uint32_t entity) {
    std::unique_lock _{g_mutex};
    const bool erased = g_rules.erase(Key{lower(motion), entity}) != 0;
    g_count = g_rules.size();
    return erased;
}

void clear_all() {
    std::unique_lock _{g_mutex};
    g_rules.clear();
    g_count = 0;
}

Stats stats() {
    std::shared_lock _{g_mutex};
    return {g_hook != nullptr, g_rules.size(), g_replaced.load(std::memory_order_relaxed)};
}

void install_hooks() {
    const auto* anchor = addresses::motion_find;
    if (anchor == nullptr || !anchor->ok()) {
        spdlog::warn("[Motion] MotionFind anchor unavailable: animation replacement disabled");
        return;
    }
    g_hook = HookManager::get().create_inline("MotionFind", reinterpret_cast<void*>(*anchor->get()), reinterpret_cast<void*>(&motion_find_hook));
    EventBus::get().on_entity_destroy([](uint32_t handle, uintptr_t) {
        if (handle == 0 || g_count.load(std::memory_order_relaxed) == 0) {
            return;
        }
        std::unique_lock _{g_mutex};
        std::erase_if(g_rules, [handle](const auto& r) { return r.first.second == handle; });
        g_count = g_rules.size();
    });
}
} // namespace nierfw::core::motion_override
