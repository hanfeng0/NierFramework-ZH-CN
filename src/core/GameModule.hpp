#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

#include <Windows.h>

namespace nierfw::core::game_module {
// Where the game's code lives. Normally it is the process exe (NieRAutomata.exe loads our dinput8.dll). When a mod
// loader hosts the game (YoRHa Protocol), the exe may be the loader's and the game a module inside it, so nothing else
// in the framework may assume GetModuleHandle(nullptr): use module() / base().
struct Host {
    std::string name;               // "YoRHa Protocol"
    std::string version;            // as reported by the host, may be empty
    uintptr_t game_base{};          // module base of the game's code
    std::filesystem::path game_dir; // folder that holds nierframework/ (the game folder)
};

// Called once, before anything else of the framework runs.
void set_host(Host host);
// nullptr when the game loaded us itself.
const Host* host();

HMODULE module();
uintptr_t base();
} // namespace nierfw::core::game_module
