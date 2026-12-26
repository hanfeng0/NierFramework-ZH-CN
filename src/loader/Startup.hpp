#pragma once

#include <Windows.h>

namespace nierfw::loader {
// Starts the framework: config, anchors and memory pools right away, the rest on its own thread. Call before the game's
// code runs. False if another copy of the framework already runs in this process (this one then stays passive).
bool start_framework(HMODULE self);
bool started();
} // namespace nierfw::loader
