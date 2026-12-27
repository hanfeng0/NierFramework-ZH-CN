#include <Windows.h>

#include <imgui.h>

#include "UiWidgets.hpp"
#include "core/AnchorResolver.hpp"
#include "core/Framework.hpp"
#include "core/GameModule.hpp"

#include "AnchorsPanel.hpp"

namespace nierfw::ui {
void draw_anchors_panel() {
    auto& resolver = core::AnchorResolver::get();
    const auto& anchors = resolver.anchors();

    if (!resolver.finished()) {
        ni::TextColored(ImVec4{1.0f, 0.8f, 0.3f, 1.0f}, "Resolving anchors...");
    } else {
        size_t ok = 0;
        for (const auto& a : anchors) {
            ok += a.ok() ? 1 : 0;
        }
        const auto color = ok == anchors.size() ? ImVec4{0.4f, 1.0f, 0.4f, 1.0f} : ImVec4{1.0f, 0.4f, 0.4f, 1.0f};
        ni::TextColored(color, "%zu / %zu anchors OK", ok, anchors.size());
    }
    if (resolver.finished()) {
        ImGui::BeginDisabled(resolver.verifying());
        if (ni::Button(resolver.verifying() ? "Verifying..." : "Verify all strategies")) {
            resolver.verify_all_async(core::game_module::module());
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
    }
    ni::TextDisabled("Hover a row for details. Full report in log.txt.");

    const uintptr_t base = g_framework != nullptr ? g_framework->game_info().base : 0;
    constexpr auto flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_Borders | ImGuiTableFlags_Resizable | ImGuiTableFlags_ScrollY;

    if (!ImGui::BeginTable("anchors", 5, flags)) {
        return;
    }

    ImGui::TableSetupScrollFreeze(0, 1);
    ni::TableSetupColumn("Status", ImGuiTableColumnFlags_WidthFixed);
    ni::TableSetupColumn("Name");
    ni::TableSetupColumn("Kind", ImGuiTableColumnFlags_WidthFixed);
    ni::TableSetupColumn("RVA", ImGuiTableColumnFlags_WidthFixed);
    ni::TableSetupColumn("Via");
    ImGui::TableHeadersRow();

    for (const auto& a : anchors) {
        ImGui::TableNextRow();
        const auto report = a.report();

        ImGui::TableNextColumn();
        switch (a.status()) {
        case core::AnchorStatus::Ok:
            ni::TextColored(report.winning_index == 0 ? ImVec4{0.4f, 1.0f, 0.4f, 1.0f} : ImVec4{1.0f, 0.8f, 0.3f, 1.0f},
                report.winning_index == 0 ? "OK" : "OK*");
            break;
        case core::AnchorStatus::Failed:
            ni::TextColored(ImVec4{1.0f, 0.4f, 0.4f, 1.0f}, "FAILED");
            break;
        default:
            ni::TextDisabled("...");
            break;
        }

        ImGui::TableNextColumn();
        ImGui::TextUnformatted(a.name().c_str());
        const bool hovered = ImGui::IsItemHovered();

        ImGui::TableNextColumn();
        ImGui::TextUnformatted(core::to_string(a.kind()));

        ImGui::TableNextColumn();
        if (const auto addr = a.get(); addr) {
            ni::Text("+0x%llX", static_cast<unsigned long long>(*addr - base));
        } else {
            ni::TextDisabled("-");
        }

        ImGui::TableNextColumn();
        if (report.winning_index >= 0) {
            ni::Text("#%d %s", report.winning_index, report.winning_strategy.c_str());
        } else {
            ni::TextDisabled("-");
        }

        if (hovered) {
            ImGui::BeginTooltip();
            ni::Text("%s (%s)", a.name().c_str(), core::to_string(a.kind()));
            if (const auto addr = a.get(); addr) {
                ni::Text("Address: 0x%llX", static_cast<unsigned long long>(*addr));
            }
            if (!a.note().empty()) {
                ni::TextDisabled("%s", a.note().c_str());
            }
            ni::Text("Strategies: %zu  (%.1f ms)", a.strategy_count(), report.elapsed_ms);
            for (const auto& f : report.failures) {
                ni::TextColored(ImVec4{1.0f, 0.6f, 0.6f, 1.0f}, "%s", f.c_str());
            }
            if (!report.verification.empty()) {
                ImGui::Separator();
                ni::Text("Verification: %s", report.verified_ok ? ni::T("all strategies agree") : ni::T("MISMATCH"));
                for (const auto& v : report.verification) {
                    ImGui::TextUnformatted(v.c_str());
                }
            }
            ImGui::EndTooltip();
        }
    }

    ImGui::EndTable();
}
} // namespace nierfw::ui
