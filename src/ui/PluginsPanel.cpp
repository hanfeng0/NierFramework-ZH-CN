#include <imgui.h>

#include <nierframework/API.h>

#include "api/plugin/PluginLoader.hpp"
#include "core/EventBus.hpp"

#include "PluginsPanel.hpp"

namespace nierfw::ui {
void draw_plugins_panel() {
    const auto list = plugin::plugins();
    ImGui::TextDisabled("%zu plugin(s) - folders: nierframework/plugins and YoRHa Protocol mods (API %d.%d)", list.size(), NIERFW_API_VERSION_MAJOR,
        NIERFW_API_VERSION_MINOR);

    for (const auto& p : list) {
        if (p.initialized) {
            ImGui::TextColored(ImVec4{0.4f, 1.0f, 0.4f, 1.0f}, "[ok] %s", p.name.c_str());
        } else {
            ImGui::TextColored(ImVec4{1.0f, 0.4f, 0.4f, 1.0f}, "[failed] %s: %s", p.name.c_str(), p.error.c_str());
        }
        if (!p.mod.empty()) {
            ImGui::SameLine();
            ImGui::TextDisabled("(YoRHa Protocol mod: %s)", p.mod.c_str());
        }
    }

    ImGui::Separator();
    ImGui::TextDisabled("Plugin UI (on_draw_ui)");
    core::EventBus::get().dispatch_draw_ui();
}
} // namespace nierfw::ui
