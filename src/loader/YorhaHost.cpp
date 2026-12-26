// NierFramework running as a native YoRHa Protocol mod: the host loads this DLL from nams/mods/nierframework/ and calls
// nams_plugin_entry before the game starts. The game may then live in a module of the host's process, dinput8.dll is not
// ours, and mod options are also shown in the host's Mod Menu.
// TODO(reversing): validate live with YoRHa Protocol 5.0 (only exercised by the smoke test's fake host so far):
// anchors next to the host's own hooks, D3D11 hook order, input blocking, Mod Menu cards.

#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

#include <Windows.h>

#include <spdlog/spdlog.h>

#include "core/GameModule.hpp"
#include "core/GameThread.hpp"
#include "core/ModSettings.hpp"
#include "core/Version.hpp"

#include "Startup.hpp"
#include "YorhaAbi.hpp"

namespace nierfw::loader::yorha {
namespace {
namespace ms = core::mod_settings;

const HostApi* g_host{};

const char* or_empty(const char* s) {
    return s != nullptr ? s : "";
}

// <install>/nams/mods/<id> -> <install>, the folder that also holds the game and nierframework/.
std::filesystem::path install_dir(const HostApi& host) {
    const auto* info = host.mod_info;
    if (info != nullptr && info->size >= offsetof(ModInfo, mod_dir) + sizeof(info->mod_dir) && info->mod_dir != nullptr) {
        const std::string text{info->mod_dir};
        std::error_code ec{};
        auto dir = std::filesystem::absolute(std::filesystem::path{std::u8string{text.begin(), text.end()}}, ec).lexically_normal();
        if (!dir.has_filename()) {
            dir = dir.parent_path(); // trailing separator
        }
        const auto install = dir.parent_path().parent_path().parent_path();
        if (!ec && std::filesystem::is_directory(install, ec)) {
            return install;
        }
    }
    return {}; // paths::game_dir falls back to the exe's folder
}

// --- Mod Menu ----------------------------------------------------------------------------------------------------------
// The host calls these every frame while its menu is open: they only touch the atomics of the option (never Lua).
ms::Option* option(const void* p) {
    return static_cast<ms::Option*>(const_cast<void*>(p));
}
bool read_switch(const void* p) {
    return p != nullptr && ms::value(*option(p)) != 0.0f;
}
void write_switch(const void* p, bool on) {
    if (p != nullptr) {
        ms::change(*option(p), on ? 1.0f : 0.0f);
    }
}
float read_number(const void* p) {
    return p != nullptr ? ms::value(*option(p)) : 0.0f;
}
void write_number(const void* p, float value) {
    if (p != nullptr) {
        ms::change(*option(p), value);
    }
}
void run_button(const void* p) {
    if (p != nullptr) {
        ms::change(*option(p), 1.0f);
    }
}
size_t read_choice(const void* p) {
    return p != nullptr ? static_cast<size_t>(ms::value(*option(p))) : 0;
}
void write_choice(const void* p, size_t index) {
    if (p != nullptr) {
        ms::change(*option(p), static_cast<float>(index));
    }
}

Text text_of(const std::string& english) {
    Text t{};
    for (auto& s : t.text) {
        s = "";
    }
    t.text[ENGLISH] = english.c_str();
    t.length[ENGLISH] = english.size();
    return t;
}

const ModMenuApi* get_mod_menu(const HostApi* host) noexcept {
    __try {
        return static_cast<const ModMenuApi*>(host->get_service(MOD_MENU_SERVICE, MOD_MENU_VERSION));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

int add_card(const ModMenuApi* menu, const char* owner, size_t length, const MenuCard* card) noexcept {
    __try {
        return menu->add(owner, length, card) ? 1 : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}

// Every string and step list belongs to the card, which is never freed. One card per owner: the title is the owner, so
// each script gets its own card. TODO(reversing): confirm live that the host takes owners other than the plugin's name.
void publish(ms::Card& card) {
    const auto* menu = get_mod_menu(g_host);
    if (menu == nullptr || menu->size < sizeof(ModMenuApi) || menu->add == nullptr) {
        spdlog::warn("[YoRHa] Mod Menu not available: the options of '{}' are only in the NierFramework menu", card.title);
        return;
    }

    std::vector<std::vector<Text>> choices(card.options.size());
    std::vector<MenuEntry> entries{};
    for (size_t i = 0; i < card.options.size(); ++i) {
        auto& o = *card.options[i];
        const auto& d = o.desc;
        for (const auto& c : d.choices) {
            choices[i].push_back(text_of(c));
        }
        MenuEntry e{};
        e.size = sizeof(MenuEntry);
        e.kind = static_cast<uint32_t>(d.kind);
        e.name = text_of(d.name);
        e.info = text_of(d.info);
        e.get = &o;
        e.set = &o;
        e.steps = d.steps.data();
        e.step_count = d.steps.size();
        e.read_switch = &read_switch;
        e.write_switch = &write_switch;
        e.read_number = &read_number;
        e.write_number = &write_number;
        e.run = &run_button;
        e.min = d.min;
        e.max = d.max;
        e.step = d.step;
        e.unit = d.unit.c_str();
        e.unit_length = d.unit.size();
        e.choices = choices[i].data();
        e.choice_count = choices[i].size();
        e.read_choice = &read_choice;
        e.write_choice = &write_choice;
        entries.push_back(e);
    }

    MenuCard desc{};
    desc.size = sizeof(MenuCard);
    desc.title = text_of(card.title);
    desc.subtitle = text_of(card.subtitle);
    desc.entries = entries.data();
    desc.entry_count = entries.size();

    switch (add_card(menu, card.title.c_str(), card.title.size(), &desc)) {
    case 1: spdlog::info("[YoRHa] '{}' added to the Mod Menu ({} options)", card.title, entries.size()); break;
    case 0:
        spdlog::warn("[YoRHa] the Mod Menu did not take '{}' (a changed option list needs a game restart); its options are still in the "
                     "NierFramework menu",
            card.title);
        break;
    default: spdlog::error("[YoRHa] the Mod Menu crashed while adding '{}'", card.title); break;
    }
}

uint32_t on_update() {
    core::game_thread::on_host_update();
    return 0;
}

const PluginApi* enter(const HostApi* host) {
    static PluginApi api{};
    api = {};
    api.size = sizeof(PluginApi);
    api.version = CORE_VERSION;
    api.interface_version = INTERFACE_VERSION;
    api.name = "NierFramework";
    api.plugin_version = NIERFW_VERSION_STRING;
    api.max_thread_count = DEFAULT_THREAD_COUNT;

    if (host == nullptr || host->size < HOST_API_MIN_SIZE || host->version != CORE_VERSION || host->game_base == 0) {
        api.refusal = REFUSED_CORE;
        return &api;
    }
    // The host refuses mods made for a newer interface; nothing we use needs more than the core tables.
    if (host->interface_version < api.interface_version) {
        api.interface_version = host->interface_version;
    }

    g_host = host;
    core::game_module::Host info{};
    info.name = "YoRHa Protocol";
    info.version = host->size >= offsetof(HostApi, host_version) + sizeof(host->host_version) ? or_empty(host->host_version) : "";
    info.game_base = host->game_base;
    info.game_dir = install_dir(*host);
    core::game_module::set_host(std::move(info));

    HMODULE self{};
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&enter), &self);
    ms::set_publisher(&publish);
    if (start_framework(self)) {
        api.on_update = &on_update;
    }
    return &api;
}
} // namespace
} // namespace nierfw::loader::yorha

extern "C" const nierfw::loader::yorha::PluginApi* nams_plugin_entry(const nierfw::loader::yorha::HostApi* host) {
    try {
        return nierfw::loader::yorha::enter(host);
    } catch (...) {
        static nierfw::loader::yorha::PluginApi failed{};
        failed.size = sizeof(failed);
        failed.version = nierfw::loader::yorha::CORE_VERSION;
        failed.refusal = nierfw::loader::yorha::REFUSED_CORE;
        failed.name = "NierFramework";
        failed.plugin_version = NIERFW_VERSION_STRING;
        return &failed;
    }
}
