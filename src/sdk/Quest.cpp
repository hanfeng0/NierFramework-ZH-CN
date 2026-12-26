#include <format>

#include "core/Addresses.hpp"
#include "core/GameThread.hpp"
#include "core/Memory.hpp"
#include "Enums.hpp"
#include "GameText.hpp"
#include "SehCall.hpp"

#include "Quest.hpp"

namespace nierfw::sdk::quest {
namespace {
constexpr uintptr_t ARRAY_DATA = 0x08;
constexpr uintptr_t ARRAY_COUNT = 0x10;
constexpr size_t STATE_SIZE = 0x20;
constexpr uintptr_t STATE_NAME = 0x10;
constexpr uintptr_t STRING_CHARS = 0x28;
constexpr uint64_t MAX_STATES = 0x10000;
constexpr size_t MAX_NAME = 128;

// Name starting with 'q' (quest states), empty for anything else or if unreadable.
std::string read_quest_state(uintptr_t chars) {
    std::string s{};
    while (s.size() < MAX_NAME) {
        const auto c = mem::safe_read<char>(chars + s.size());
        if (!c || (s.empty() && *c != 'q')) {
            return {};
        }
        if (*c == '\0') {
            return s;
        }
        s.push_back(*c);
    }
    return {};
}
} // namespace

std::string key(int32_t id) {
    return std::format("q{:03d}", id);
}

bool owns_state(int32_t id, std::string_view state) {
    const auto k = key(id);
    return state.size() > k.size() && state.starts_with(k) && (state[k.size()] == '/' || state[k.size()] == '_');
}

std::optional<std::vector<std::string>> active_states() {
    const auto* a = addresses::scene_states;
    if (a == nullptr || !a->ok()) {
        return std::nullopt;
    }
    const auto array = *a->get();
    const auto data = mem::safe_read<uintptr_t>(array + ARRAY_DATA);
    const auto count = mem::safe_read<uint64_t>(array + ARRAY_COUNT);
    if (!data || !count || *count > MAX_STATES) {
        return std::nullopt;
    }
    std::vector<std::string> out{};
    for (uint64_t i = 0; i < *count; ++i) {
        const auto node = mem::safe_read<uintptr_t>(*data + i * STATE_SIZE + STATE_NAME);
        if (!node || *node == 0) {
            continue;
        }
        const auto chars = mem::safe_read<uintptr_t>(*node + STRING_CHARS);
        if (!chars || *chars == 0) {
            continue;
        }
        if (auto s = read_quest_state(*chars); !s.empty()) {
            out.push_back(std::move(s));
        }
    }
    return out;
}

std::optional<bool> is_complete(int32_t id) {
    const auto* a = addresses::quest_is_complete;
    if (a == nullptr || !a->ok() || !enums::name_of(enums::quest, id) || !core::game_thread::is_game_thread()) {
        return std::nullopt;
    }
    const uint64_t args[4]{}; // second argument 0 = also count the saved "_DONE" / "_FIN" marks, like the completion rate
    uint64_t out{};
    if (!seh::call_generic(*a->get(), static_cast<uint32_t>(id), args, 0, false, &out)) {
        return std::nullopt;
    }
    return static_cast<int32_t>(out) != 0;
}

std::optional<std::string> name(int32_t id) {
    return text::get(std::format("PAUSE_QUEST_NAME_{}", key(id)));
}
} // namespace nierfw::sdk::quest
