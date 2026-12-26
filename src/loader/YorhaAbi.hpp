// Binary interface between YoRHa Protocol (the host) and a native mod: plain C layouts, only what NierFramework uses.
// The export name nams_plugin_entry is what the host looks for in a mod's DLL.
#pragma once

#include <cstddef>
#include <cstdint>

namespace nierfw::loader::yorha {
inline constexpr uint32_t CORE_VERSION = 1;
inline constexpr uint32_t INTERFACE_VERSION = 0x000200; // 0.2.0, major << 16 | minor << 8 | patch
inline constexpr uint32_t REFUSED_CORE = 1;             // PluginApi::refusal

struct ModInfo {
    uint32_t size;
    const char* mod_id;
    const char* mod_version;
    const char* author;
    const char* issues_url;
    const char* support_url;
    const char* mod_dir; // <install>/nams/mods/<id>
    const char* config_dir;
};

struct HostApi {
    uint32_t size;
    uint32_t version;
    uint32_t interface_version;
    void* install_hook;
    const void* services;
    uintptr_t (*resolve_address)(uint64_t);
    uintptr_t game_base;
    const ModInfo* mod_info;
    const void* (*get_service)(uint32_t id, uint32_t version);
    // Newer hosts only: check `size` first.
    const char* host_version;
    bool (*is_plugin_loaded)(const uint8_t* name, size_t length);
    bool (*is_mod_loaded)(const uint8_t* id, size_t length);
    uint32_t (*graphics_backend)(); // 0 unknown, 1 D3D11, 2 D3D12
};
inline constexpr size_t HOST_API_MIN_SIZE = offsetof(HostApi, host_version);

// What the entry point returns. Every callback may be null; the framework has its own hooks and only takes the update.
struct PluginApi {
    static constexpr size_t CALLBACKS_BEFORE_UPDATE = 2;
    static constexpr size_t CALLBACKS_AFTER_UPDATE = 62;

    uint32_t size;
    uint32_t version;
    uint32_t interface_version;
    uint32_t refusal; // 0 = loaded
    uint32_t unresolved_bindings;
    const char* name;
    const char* plugin_version;
    uint8_t max_thread_count; // job threads of the entity update; the host uses the smallest value asked for
    void* before_update[CALLBACKS_BEFORE_UPDATE];
    uint32_t (*on_update)(); // game logic task, before the scene update; 0 = continue normally
    void* after_update[CALLBACKS_AFTER_UPDATE];
    const void* refusal_detail;
};
static_assert(sizeof(void*) == 8 && offsetof(HostApi, host_version) == 64 && sizeof(HostApi) == 96);
static_assert(offsetof(PluginApi, on_update) == 64 && sizeof(PluginApi) == 576);

inline constexpr uint8_t DEFAULT_THREAD_COUNT = 6; // the host's own default: no limit asked for

// --- Mod Menu service: options of a mod in the game-styled menu -------------------------------------------------------
inline constexpr uint32_t MOD_MENU_SERVICE = 14;
inline constexpr uint32_t MOD_MENU_VERSION = 1;
inline constexpr size_t LANGUAGES = 9;
inline constexpr size_t ENGLISH = 1; // an empty text falls back to English

struct Text {
    const char* text[LANGUAGES]; // UTF-8, not NUL-terminated
    size_t length[LANGUAGES];
};

struct MenuEntry {
    uint32_t size;
    uint32_t kind; // 0 switch, 1 button, 2 stepper, 3 slider, 4 choice
    Text name;
    Text info;
    const void* get; // opaque to the host: handed back to the functions below
    const void* set;
    const float* steps;
    size_t step_count;
    bool (*read_switch)(const void* get);
    void (*write_switch)(const void* set, bool on);
    float (*read_number)(const void* get);
    void (*write_number)(const void* set, float value);
    void (*run)(const void* set);
    float min;
    float max;
    float step;
    const char* unit;
    size_t unit_length;
    const Text* choices;
    size_t choice_count;
    size_t (*read_choice)(const void* get);
    void (*write_choice)(const void* set, size_t index);
};

struct MenuCard {
    uint32_t size;
    Text title;
    Text subtitle;
    const MenuEntry* entries;
    size_t entry_count;
};

struct ModMenuApi {
    uint32_t size;
    bool (*add)(const char* owner, size_t owner_length, const MenuCard* card); // one card per owner
};
} // namespace nierfw::loader::yorha
