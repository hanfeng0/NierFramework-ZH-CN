#include <algorithm>
#include <cmath>
#include <format>
#include <string>

#include <imgui.h>

#include "core/GameModule.hpp"
#include "core/ModSettings.hpp"

#include "ModSettingsPanel.hpp"

namespace nierfw::ui {
namespace {
namespace ms = core::mod_settings;

void draw_option(ms::Option& o) {
    const auto& d = o.desc;
    const float current = ms::value(o);
    const char* name = d.name.c_str();
    // The unit is part of a printf format: a literal % must be doubled.
    const auto number_format = [&] {
        std::string f = "%.2f";
        for (const char c : d.unit) {
            f += c == '%' ? "%%" : std::string(1, c);
        }
        return f;
    };

    switch (d.kind) {
    case ms::Kind::Switch: {
        bool on = current != 0.0f;
        if (ImGui::Checkbox(name, &on)) {
            ms::change(o, on ? 1.0f : 0.0f);
        }
        break;
    }
    case ms::Kind::Button:
        if (ImGui::Button(name)) {
            ms::change(o, 1.0f);
        }
        break;
    case ms::Kind::Slider: {
        float v = current;
        if (ImGui::SliderFloat(name, &v, d.min, d.max, number_format().c_str(), ImGuiSliderFlags_AlwaysClamp)) {
            ms::change(o, d.step > 0.0f ? d.min + std::round((v - d.min) / d.step) * d.step : v);
        }
        break;
    }
    case ms::Kind::Stepper: {
        const auto it = std::ranges::find(d.steps, current);
        int i = it != d.steps.end() ? static_cast<int>(it - d.steps.begin()) : 0;
        const auto label = std::format("{:g}{}", current, d.unit);
        // The label is data, not a format string.
        std::string safe{};
        for (const char c : label) {
            safe += c == '%' ? "%%" : std::string(1, c);
        }
        if (!d.steps.empty() && ImGui::SliderInt(name, &i, 0, static_cast<int>(d.steps.size()) - 1, safe.c_str(), ImGuiSliderFlags_AlwaysClamp)) {
            ms::change(o, d.steps[static_cast<size_t>(i)]);
        }
        break;
    }
    case ms::Kind::Choice: {
        const auto i = static_cast<size_t>(current);
        if (ImGui::BeginCombo(name, i < d.choices.size() ? d.choices[i].c_str() : "")) {
            for (size_t c = 0; c < d.choices.size(); ++c) {
                ImGui::PushID(static_cast<int>(c));
                if (ImGui::Selectable(d.choices[c].c_str(), c == i)) {
                    ms::change(o, static_cast<float>(c));
                }
                ImGui::PopID();
            }
            ImGui::EndCombo();
        }
        break;
    }
    }
    if (!d.info.empty()) {
        ImGui::SetItemTooltip("%s", d.info.c_str());
    }
}
} // namespace

void draw_mod_settings_panel() {
    const auto cards = ms::active_cards();
    if (cards.empty()) {
        ImGui::TextDisabled("No loaded script declares options (nier.settings.add).");
        return;
    }
    if (const auto* host = core::game_module::host()) {
        ImGui::TextDisabled("Also in the Mod Menu of %s.", host->name.c_str());
    }
    for (auto* card : cards) {
        ImGui::PushID(card);
        if (ImGui::CollapsingHeader(card->title.c_str(), ImGuiTreeNodeFlags_DefaultOpen)) {
            if (!card->subtitle.empty()) {
                ImGui::TextDisabled("%s", card->subtitle.c_str());
            }
            for (auto& o : card->options) {
                ImGui::PushID(static_cast<int>(o->index));
                draw_option(*o);
                ImGui::PopID();
            }
        }
        ImGui::PopID();
    }
}
} // namespace nierfw::ui
