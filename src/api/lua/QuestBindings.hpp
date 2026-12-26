#pragma once

#include <sol/sol.hpp>

namespace nierfw::lua {
// Registers nier.quest (one id per side quest + get / list / is_complete) and nier.weapon (one item id per weapon).
void bind_quest(sol::state& lua, sol::table nier);
} // namespace nierfw::lua
