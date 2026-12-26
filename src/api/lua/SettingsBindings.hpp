#pragma once

#include <functional>
#include <string>

#include <sol/sol.hpp>

namespace nierfw::lua {
// nier.settings.add: options of a mod, shown in the Scripts tab (unless the script draws its own UI) and in the YoRHa Protocol Mod Menu.
void bind_settings(sol::state& lua, sol::table nier);

// Runs fn(args...) as `script` with the usual error reporting; false if it failed.
using SettingsCall = std::function<bool(const std::string& script, const sol::protected_function& fn, sol::object key, sol::object value)>;

// Once per tick with the Lua mutex held: delivers the changes made in the menus to the scripts' tables and callbacks,
// shows the menus the values scripts changed themselves, and saves what changed.
void tick_settings(sol::state& lua, const SettingsCall& call);
// Before the Lua state is destroyed: saves pending changes and forgets the cards.
void unload_settings();
} // namespace nierfw::lua
