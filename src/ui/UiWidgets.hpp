#pragma once

#include <cstddef>
#include <iterator>
#include <utility>

#include <imgui.h>

#include "I18n.hpp"

// 汉化版：框架界面里所有带文案的 ImGui 控件都从这里走，先 tr(英文原文) 再转给 ImGui。
// 参数里的动态数据（数字、名字）不受影响；带 ## 的 ID 后缀保留在译文里，控件 ID 不冲突。
namespace nierfw::ui::ni {

inline const char* T(const char* s) {
    return i18n::tr(s);
}

template <typename... Args> inline void Text(const char* fmt, Args&&... args) {
    ImGui::Text(T(fmt), std::forward<Args>(args)...);
}

template <typename... Args> inline void TextColored(const ImVec4& col, const char* fmt, Args&&... args) {
    ImGui::TextColored(col, T(fmt), std::forward<Args>(args)...);
}

template <typename... Args> inline void TextDisabled(const char* fmt, Args&&... args) {
    ImGui::TextDisabled(T(fmt), std::forward<Args>(args)...);
}

template <typename... Args> inline void TextWrapped(const char* fmt, Args&&... args) {
    ImGui::TextWrapped(T(fmt), std::forward<Args>(args)...);
}

template <typename... Args> inline void BulletText(const char* fmt, Args&&... args) {
    ImGui::BulletText(T(fmt), std::forward<Args>(args)...);
}

template <typename... Args> inline void SetTooltip(const char* fmt, Args&&... args) {
    ImGui::SetTooltip(T(fmt), std::forward<Args>(args)...);
}

template <typename... Args> inline void SetItemTooltip(const char* fmt, Args&&... args) {
    ImGui::SetItemTooltip(T(fmt), std::forward<Args>(args)...);
}

inline bool Button(const char* label, const ImVec2& size = ImVec2(0, 0)) {
    return ImGui::Button(T(label), size);
}

inline bool Checkbox(const char* label, bool* v) {
    return ImGui::Checkbox(T(label), v);
}

inline bool CollapsingHeader(const char* label, ImGuiTreeNodeFlags flags = 0) {
    return ImGui::CollapsingHeader(T(label), flags);
}

inline bool TreeNode(const char* label) {
    return ImGui::TreeNode(T(label));
}

inline bool Selectable(const char* label, bool selected = false, ImGuiSelectableFlags flags = 0, const ImVec2& size = ImVec2(0, 0)) {
    return ImGui::Selectable(T(label), selected, flags, size);
}

inline bool BeginTabItem(const char* label, bool* p_open = nullptr, ImGuiTabItemFlags flags = 0) {
    return ImGui::BeginTabItem(T(label), p_open, flags);
}

inline void TableSetupColumn(const char* label, ImGuiTableColumnFlags flags = 0, float init_width_or_weight = 0.0f, ImGuiID user_data = 0) {
    ImGui::TableSetupColumn(T(label), flags, init_width_or_weight, user_data);
}

inline void SeparatorText(const char* label) {
    ImGui::SeparatorText(T(label));
}

inline bool SliderFloat(const char* label, float* v, float v_min, float v_max, const char* format = "%.3f", ImGuiSliderFlags flags = 0) {
    return ImGui::SliderFloat(T(label), v, v_min, v_max, format, flags);
}

inline bool SliderInt(const char* label, int* v, int v_min, int v_max, const char* format = "%d", ImGuiSliderFlags flags = 0) {
    return ImGui::SliderInt(T(label), v, v_min, v_max, format, flags);
}

inline bool InputText(const char* label, char* buf, size_t buf_size, ImGuiInputTextFlags flags = 0) {
    return ImGui::InputText(T(label), buf, buf_size, flags);
}

inline bool InputTextWithHint(const char* label, const char* hint, char* buf, size_t buf_size, ImGuiInputTextFlags flags = 0) {
    return ImGui::InputTextWithHint(T(label), T(hint), buf, buf_size, flags);
}

inline bool BeginCombo(const char* label, const char* preview_value, ImGuiComboFlags flags = 0) {
    return ImGui::BeginCombo(T(label), preview_value, flags);
}

inline bool Combo(const char* label, int* current_item, const char* const items[], int items_count, int popup_max_height_in_items = -1) {
    // 下拉项同样走词表：把每一项按 tr 映射后临时传给 ImGui（译文是静态字符串，生命周期足够）。
    if (i18n::chinese() && items != nullptr && items_count > 0) {
        const char* translated[64]{};
        if (items_count <= static_cast<int>(std::size(translated))) {
            for (int i = 0; i < items_count; ++i) {
                translated[i] = T(items[i]);
            }
            return ImGui::Combo(T(label), current_item, translated, items_count, popup_max_height_in_items);
        }
    }
    return ImGui::Combo(T(label), current_item, items, items_count, popup_max_height_in_items);
}

inline void FilterDraw(ImGuiTextFilter& filter, const char* label, float width = 0.0f) {
    filter.Draw(T(label), width);
}

} // namespace nierfw::ui::ni