#pragma once

#include <Windows.h>

namespace nierfw::loader {
// Loads %SystemRoot%\System32\dinput8.dll (once, thread-safe). Returns nullptr on failure.
HMODULE load_original_dinput8();
// Hooks the system DirectInput8Create itself, for when this DLL is not the game's dinput8.dll.
void hook_system_dinput8();
} // namespace nierfw::loader
