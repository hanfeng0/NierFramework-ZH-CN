#pragma once

#include <format>
#include <string>

// 汉化版语言层：英文原文 -> 简体中文查表。找不到原文时原样返回英文（回退安全）。
// 由 Renderer::initialize 在 ImGui 启动时读取 config.ini [General] Language 决定语言。
namespace nierfw::i18n {
// chinese=false 时界面保持英文原文（config.ini 里 Language=en）
void init(bool chinese);
bool chinese();
// 返回 en 的简体中文译文（仅中文模式）；没有词条时返回 en。
const char* tr(const char* en);

// 运行期译文 + std::format（std::format 的格式串必须是常量表达式，查表结果不行，所以走 vformat）。
template <typename... Args> inline std::string fmt(const char* en, Args&&... args) {
    return std::vformat(tr(en), std::make_format_args(args...));
}
} // namespace nierfw::i18n