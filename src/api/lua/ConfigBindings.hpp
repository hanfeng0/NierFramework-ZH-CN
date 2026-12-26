#pragma once

#include <optional>
#include <string>

#include <sol/sol.hpp>

namespace nierfw::lua {
// Registers nier.config: load / save a script's settings table as nierframework/<name>.cfg ("key=value" lines, nested
// tables as dotted keys). Any thread.
void bind_config(sol::state& lua, sol::table nier);

// The same two operations for other bindings. load: false if there is no file. save: the error, or nullopt.
bool config_load(const std::string& name, sol::table settings, sol::state_view lua);
std::optional<std::string> config_save(const std::string& name, const sol::table& settings);
} // namespace nierfw::lua
