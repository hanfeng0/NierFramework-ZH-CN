#pragma once

#include <filesystem>
#include <string>

namespace nierfw::paths {
// Folder that contains the game executable (as told by the mod loader when one hosts the game).
std::filesystem::path game_dir();
// <game_dir>/nierframework (created if missing).
std::filesystem::path framework_dir();
// <game_dir>/nams, the YoRHa Protocol folder (not created; may not exist).
std::filesystem::path nams_dir();
// UTF-8 for logging (path::string() throws on non-ASCII under the ANSI codepage).
std::string to_utf8(const std::filesystem::path& p);
} // namespace nierfw::paths
