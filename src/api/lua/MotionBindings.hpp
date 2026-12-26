#pragma once

#include <sol/sol.hpp>

namespace nierfw::lua {
// nier.motion: replaces animations of the game (another motion of the character, or a .mot file). Any thread.
void bind_motion(sol::state& lua, sol::table nier);

// Motion number argument: 1..4 hex digits ("0100") or an integer. Raises a Lua error naming `fn` otherwise.
uint32_t motion_number(const char* fn, const sol::object& motion);
} // namespace nierfw::lua
