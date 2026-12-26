#pragma once

#include <string>

namespace nierfw::ui {
// Scripts tab: the options a script declares with nier.settings.add, one collapsed header per card.
void draw_script_options(const std::string& script);
} // namespace nierfw::ui
