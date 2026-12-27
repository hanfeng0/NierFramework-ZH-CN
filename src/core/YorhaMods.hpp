#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// NierFramework mods packaged as YoRHa Protocol mods.
//
// A YoRHa Protocol mod is a folder nams/mods/<folder>/ with a mod.toml. The host only accepts the keys it knows (an unknown
// key makes it skip the mod), so a NierFramework mod is marked with the standard dependency field:
//
//     id = "pod_pilot"
//     display_name = "Pod Pilot"
//     version = "1.1.0"
//     author = "..."
//     requires = ["nierframework"]
//
// and keeps the same layout as a normal install inside that folder: nierframework/autorun/*.lua and nierframework/plugins/*.dll.
// The launcher lists such a mod, warns when NierFramework is missing and can turn it off (nams/disabled_mods.toml).
// These mods are read in both install modes: with YoRHa Protocol and with our dinput8.dll.
namespace nierfw::core::yorha_mods {
// The id this framework has as a YoRHa Protocol mod (data/yorha/mod.toml).
inline constexpr std::string_view k_framework_id = "nierframework";

struct Manifest {
    std::string id;
    std::string display_name;
    std::string version;
    std::string author;
    std::vector<std::string> required; // the `requires` key (a C++20 keyword)
    // Why the host would skip this mod (unknown key, wrong type, a table, no id); empty = none. Such a mod is not loaded
    // by us either, so a mistake shows up in the normal install too.
    std::string problem;
};

// Parses the subset of TOML a mod.toml uses: root keys with a string or an array of strings (comments, both string
// quotings, arrays over several lines). nullopt = not readable TOML (for this subset).
std::optional<Manifest> parse_manifest(std::string_view text);

// Entries of disabled_mods.toml (`disabled = [...]`), normalized like the launcher does (slashes, no outer '/').
std::vector<std::string> parse_disabled(std::string_view text);

// The host's id rule: lower case, anything outside [a-z0-9_] becomes '_'.
std::string nams_id(std::string_view raw);

// True when rel_path (relative to nams/, e.g. "mods/pod_pilot") is disabled: equal to an entry or inside one.
bool is_disabled(const std::vector<std::string>& entries, std::string_view rel_path);

struct Mod {
    std::string folder; // folder name under nams/mods/
    Manifest manifest;
    std::filesystem::path root; // nams/mods/<folder>
    bool disabled{};            // listed in disabled_mods.toml: nothing of it is loaded

    std::string label() const { return manifest.display_name.empty() ? folder : manifest.display_name; }
    std::filesystem::path autorun_dir() const { return root / L"nierframework" / L"autorun"; }
    std::filesystem::path plugins_dir() const { return root / L"nierframework" / L"plugins"; }
};

// Every mod under <nams_dir>/mods/ that requires NierFramework, sorted by folder name. Hidden folders ('.', '_') and
// folders without a readable mod.toml are skipped. A missing nams/ folder = empty list.
// The game's folder is paths::nams_dir().
std::vector<Mod> scan(const std::filesystem::path& nams_dir);
}// namespace nierfw::core::yorha_mods
