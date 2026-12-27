#include <algorithm>
#include <filesystem>
#include <format>
#include <mutex>

#include <Windows.h>

#include <spdlog/spdlog.h>

#include "core/Paths.hpp"
#include "core/YorhaMods.hpp"

#include "PluginApi.hpp"
#include "SehInvoke.hpp"

#include "PluginLoader.hpp"

namespace nierfw::plugin {
namespace {
std::mutex g_mutex{};
std::vector<PluginInfo> g_plugins{};

PluginInfo load_one(const std::filesystem::path& path) {
    PluginInfo info{paths::to_utf8(path.filename())};

    // LOAD_WITH_ALTERED_SEARCH_PATH: dependencies next to the plugin are found too.
    const auto module = LoadLibraryExW(path.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (module == nullptr) {
        info.error = std::format("LoadLibrary failed (error {})", GetLastError());
        return info;
    }
    info.loaded = true;

    if (const auto required = reinterpret_cast<NierFWPluginRequiredVersionFn>(GetProcAddress(module, "nierfw_plugin_required_version"));
        required != nullptr) {
        NierFWPluginVersion v{};
        required(&v);
        if (v.major != NIERFW_API_VERSION_MAJOR || v.minor > NIERFW_API_VERSION_MINOR) {
            info.error = std::format("requires API {}.{}, framework provides {}.{}", v.major, v.minor, NIERFW_API_VERSION_MAJOR,
                NIERFW_API_VERSION_MINOR);
            return info;
        }
    }

    const auto init = reinterpret_cast<NierFWPluginInitializeFn>(GetProcAddress(module, "nierfw_plugin_initialize"));
    if (init == nullptr) {
        info.error = "missing export nierfw_plugin_initialize";
        return info;
    }

    const NierFWPluginInitParam param{NIERFW_API_VERSION_MAJOR, NIERFW_API_VERSION_MINOR, module, functions()};
    bool ok = false;
    if (!invoke_initialize(init, &param, &ok)) {
        info.error = "nierfw_plugin_initialize crashed (SEH exception)";
        return info;
    }
    if (!ok) {
        info.error = "nierfw_plugin_initialize returned false";
        return info;
    }

    info.initialized = true;
    return info;
}
} // namespace

void load_all() {
    const auto dir = paths::framework_dir() / L"plugins";
    std::error_code ec{};
    std::filesystem::create_directories(dir, ec);

    // nierframework/plugins first, then nierframework/plugins/ of every YoRHa Protocol mod that requires the framework
    // (not its mod.toml `plugin`: that one is for the host).
    struct Source {
        std::filesystem::path dir;
        std::string mod;
    };
    std::vector<Source> sources{{dir, {}}};
    for (const auto& mod : core::yorha_mods::scan(paths::nams_dir())) {
        if (!mod.disabled && std::filesystem::is_directory(mod.plugins_dir(), ec)) {
            sources.push_back({mod.plugins_dir(), mod.label()});
        }
    }

    size_t count = 0;
    for (const auto& source : sources) {
        std::vector<std::filesystem::path> files{};
        for (const auto& entry : std::filesystem::directory_iterator{source.dir, ec}) {
            if (entry.is_regular_file() && entry.path().extension() == L".dll") {
                files.push_back(entry.path());
            }
        }
        std::sort(files.begin(), files.end());

        for (const auto& file : files) {
            const auto name = paths::to_utf8(file.filename());
            PluginInfo info{};
            {
                std::scoped_lock _{g_mutex};
                if (std::ranges::any_of(g_plugins, [&](const PluginInfo& p) { return p.name == name; })) {
                    info.name = name + " [" + source.mod + "]";
                    info.mod = source.mod;
                    info.error = "not loaded: a plugin with this name is already loaded (installed twice?)";
                    spdlog::warn("[Plugin] {}: {}", info.name, info.error);
                    g_plugins.push_back(std::move(info));
                    continue;
                }
            }

            info = load_one(file);
            info.mod = source.mod;
            ++count;
            if (info.initialized) {
                spdlog::info("[Plugin] Loaded {}{}", info.name, info.mod.empty() ? "" : " (YoRHa Protocol mod " + info.mod + ")");
            } else {
                spdlog::error("[Plugin] {}: {}", info.name, info.error);
            }

            std::scoped_lock _{g_mutex};
            g_plugins.push_back(std::move(info));
        }
    }

    spdlog::info("[Plugin] {} plugin(s) in {} and {} YoRHa Protocol mod folder(s)", count, paths::to_utf8(dir), sources.size() - 1);
}

std::vector<PluginInfo> plugins() {
    std::scoped_lock _{g_mutex};
    return g_plugins;
}
} // namespace nierfw::plugin
