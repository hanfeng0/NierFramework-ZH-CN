#pragma once

#include <string>
#include <vector>

namespace nierfw::plugin {
struct PluginInfo {
    std::string name;
    std::string mod;    // YoRHa Protocol mod it comes from (display name), empty = nierframework/plugins
    bool loaded{};      // LoadLibrary succeeded
    bool initialized{}; // nierfw_plugin_initialize returned true
    std::string error;
};

// Loads every DLL in nierframework/plugins (sorted), then in nierframework/plugins/ of YoRHa Protocol mods that require
// the framework (core/YorhaMods), and initializes it. Call once, on the init thread,
// after anchors are resolved. Plugins are never unloaded.
void load_all();

std::vector<PluginInfo> plugins(); // thread-safe copy
} // namespace nierfw::plugin
