// A stand-in for YoRHa Protocol: loads NierFramework the way the host does (nams_plugin_entry before the "game" starts,
// the game in a module that is not the exe) and offers a Mod Menu that changes every option it was given.
#pragma once

#include <cstdio>
#include <string>
#include <vector>

#include <Windows.h>

#include "loader/YorhaAbi.hpp"

namespace fake_host {
namespace abi = nierfw::loader::yorha;

inline std::vector<abi::MenuEntry> g_entries{}; // copied, like a host has to: the card only lives during the call
inline std::string g_title{};
inline const abi::PluginApi* g_plugin{};

inline bool add_card(const char* owner, size_t owner_length, const abi::MenuCard* card) {
    if (card->size != sizeof(abi::MenuCard) || owner_length == 0 || owner == nullptr) {
        return false;
    }
    g_title.assign(card->title.text[abi::ENGLISH], card->title.length[abi::ENGLISH]);
    g_entries.assign(card->entries, card->entries + card->entry_count);
    return true;
}
inline const abi::ModMenuApi g_menu{sizeof(abi::ModMenuApi), &add_card};

inline const void* get_service(uint32_t id, uint32_t version) {
    return id == abi::MOD_MENU_SERVICE && version == abi::MOD_MENU_VERSION ? &g_menu : nullptr;
}

// game_exe: mapped (sections only, none of its code runs) as the game's module, so the anchors resolve and the hooks go
// in like in the real host. nullptr = a module without any anchor.
inline bool start(HMODULE framework, const char* mod_dir, const wchar_t* game_exe) {
    using Entry = const abi::PluginApi* (*)(const abi::HostApi*);
    const auto entry = reinterpret_cast<Entry>(GetProcAddress(framework, "nams_plugin_entry"));
    if (entry == nullptr) {
        std::printf("FAIL: nams_plugin_entry not exported\n");
        return false;
    }

    // A host without the tables we need must get a refusal, not a crash.
    abi::HostApi old_host{};
    old_host.size = 16;
    if (const auto* refused = entry(&old_host); refused == nullptr || refused->refusal == 0) {
        std::printf("FAIL: an old host was not refused\n");
        return false;
    }

    static abi::ModInfo info{};
    info.size = sizeof(info);
    info.mod_id = "nierframework";
    info.mod_dir = mod_dir;
    static abi::HostApi host{};
    host.size = sizeof(host);
    host.version = abi::CORE_VERSION;
    host.interface_version = abi::INTERFACE_VERSION;
    host.game_base = reinterpret_cast<uintptr_t>(
        game_exe != nullptr ? LoadLibraryExW(game_exe, nullptr, DONT_RESOLVE_DLL_REFERENCES) : LoadLibraryW(L"version.dll"));
    if (host.game_base == 0) {
        std::printf("FAIL: could not map the game module\n");
        return false;
    }
    host.mod_info = &info;
    host.get_service = &get_service;
    host.host_version = "smoke-test";
    g_plugin = entry(&host);
    if (g_plugin == nullptr || g_plugin->refusal != 0 || g_plugin->on_update == nullptr || g_plugin->size != sizeof(abi::PluginApi)) {
        std::printf("FAIL: the framework refused the host\n");
        return false;
    }
    return true;
}

// The host's game logic runs on worker threads: call the update from one that is not the render thread.
inline void tick() {
    const auto thread = CreateThread(
        nullptr, 0, [](LPVOID) -> DWORD { return g_plugin->on_update(); }, nullptr, 0, nullptr);
    if (thread != nullptr) {
        WaitForSingleObject(thread, INFINITE);
        CloseHandle(thread);
    }
}

inline bool use_menu() {
    if (g_title != "Smoke settings" || g_entries.size() != 5) {
        std::printf("FAIL: Mod Menu card '%s' with %zu entries\n", g_title.c_str(), g_entries.size());
        return false;
    }
    const auto& e = g_entries;
    if (!e[0].read_switch(e[0].get) || e[1].read_number(e[1].get) != 1.0f || e[2].read_choice(e[2].get) != 1) {
        std::printf("FAIL: Mod Menu does not show the script's values\n");
        return false;
    }
    e[0].write_switch(e[0].set, false);
    e[1].write_number(e[1].set, 9.0f); // out of range: clamped to 2
    e[2].write_choice(e[2].set, 0);
    e[4].run(e[4].set);
    return !e[0].read_switch(e[0].get) && e[1].read_number(e[1].get) == 2.0f;
}
} // namespace fake_host
