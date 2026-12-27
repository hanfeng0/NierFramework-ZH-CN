#include <algorithm>

#include <imgui.h>

#include "api/lua/ScriptRunner.hpp"

#include "ModSettingsPanel.hpp"
#include "ScriptsPanel.hpp"

namespace nierfw::ui {
namespace {
constexpr ImVec4 RED{1.0f, 0.4f, 0.4f, 1.0f};
constexpr ImVec4 YELLOW{1.0f, 0.8f, 0.3f, 1.0f};

void draw_error(const lua::ScriptRunner::ScriptInfo& s) {
    ImGui::TextColored(s.loaded ? YELLOW : RED, "[%s] %s", s.loaded ? "callback disabled" : "load error", s.name.c_str());
    ImGui::Indent();
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(s.error.c_str());
    ImGui::PopTextWrapPos();
    ImGui::Unindent();
}
} // namespace

// Everything about a script is here: problems first, then each mod's own UI, then the options (nier.settings) of the
// scripts that don't draw a UI. The full file list is collapsed so it doesn't push the mods down.
void draw_scripts_panel() {
    auto& runner = lua::ScriptRunner::get();
    const auto scripts = runner.scripts();
    const auto failed = std::ranges::count_if(scripts, [](const auto& s) { return !s.loaded || !s.error.empty(); });

    if (ImGui::Button("Reload scripts")) {
        runner.request_reload();
    }
    ImGui::SameLine();
    ImGui::TextDisabled("%zu script(s), %lld with errors - folders: nierframework/autorun and YoRHa Protocol mods", scripts.size(),
        static_cast<long long>(failed));

    for (const auto& s : scripts) {
        if (!s.loaded || !s.error.empty()) {
            draw_error(s);
        }
    }
    if (ImGui::TreeNode("Loaded files")) {
        for (const auto& s : scripts) {
            if (s.loaded) {
                ImGui::BulletText("%s", s.name.c_str());
                if (!s.mod.empty()) {
                    ImGui::SameLine();
                    ImGui::TextDisabled("(YoRHa Protocol mod: %s)", s.mod.c_str());
                }
            }
        }
        ImGui::TreePop();
    }

    ImGui::Separator();
    runner.on_draw_ui();
    for (const auto& s : scripts) {
        if (s.loaded && !s.draws_ui) {
            draw_script_options(s.name);
        }
    }
}
} // namespace nierfw::ui
