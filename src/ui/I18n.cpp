#include <string_view>
#include <unordered_map>

#include "I18n.hpp"

namespace nierfw::i18n {
namespace {
bool g_chinese = true;

struct Entry {
    std::string_view en;
    std::string_view zh;
};

// 简体中文词表：键是源码里的英文原文（含格式占位符 / ## ID 后缀），值是中文。
constexpr Entry kZh[] = {
    // ---- 页签 ----
    {"General", "常规"},
    {"Player", "玩家"},
    {"Game", "游戏"},
    {"Functions", "函数"},
    {"Scripts", "脚本"},
    {"Plugins", "插件"},
    {"Log", "日志"},
    {"Entities", "实体"},
    {"Camera", "相机"},
    {"Anchors", "锚点"},
    {"Hooks", "钩子"},
    {"Diagnostics", "诊断"},

    // ---- 通用列名 ----
    {"Name", "名称"},
    {"Type", "类型"},
    {"Address", "地址"},
    {"Status", "状态"},
    {"Class", "类"},
    {"Handle", "句柄"},
    {"Kind", "类型"},

    // ---- Menu.cpp：常规页签 / 诊断 / 钩子 ----
    {"Base: 0x%llX  Size: 0x%X  PE timestamp: 0x%08X", "基址: 0x%llX  大小: 0x%X  PE 时间戳: 0x%08X"},
    {"Tick source: %s   (game thread id: %u)", "Tick 来源: %s   （游戏线程 id: %u）"},
    {"GameUpdate: %.1f/s  tid %u%s  (total %llu)", "GameUpdate: %.1f/秒  tid %u%s  （累计 %llu）"},
    {" [varies]", " [波动]"},
    {"Present:    %.1f/s  tid %u", "Present:    %.1f/秒  tid %u"},
    {"Spawns:     %llu    last tid %u", "实体生成: %llu    上次 tid %u"},
    {"Script functions: table unavailable", "脚本函数：函数表不可用"},
    {"Script functions: %zu nodes, %zu point into code, list %s", "脚本函数：%zu 个节点，%zu 个指向代码，链表 %s"},
    {"closed (circular)", "已闭合（循环）"},
    {"NOT closed", "未闭合"},
    {"Memory pools: not changed (%s)", "内存池：未修改（%s）"},
    {"Memory pools: %zu sizes changed by [Memory] in config.ini", "内存池：已按 config.ini 的 [Memory] 修改 %zu 项大小"},
    {"Memory pools: game sizes", "内存池：游戏原始大小"},
    {"Memory pool sizes", "内存池大小"},
    {"Unavailable (MemoryPoolSetup anchor not found)", "不可用（未找到 MemoryPoolSetup 锚点）"},
    {"  Insert: open / close this menu", "  Insert：打开 / 关闭本菜单"},
    {"Game: %s (supported build)", "游戏：%s（受支持的版本）"},
    {"Game: %s (unknown build 0x%08X: some features may be disabled)", "游戏：%s（未知版本 0x%08X：部分功能可能被禁用）"},
    {"Running as a mod of %s %s", "以 %s %s 的模组身份运行"},
    {"Features: finding game addresses...", "功能：正在查找游戏地址……"},
    {"Features: all available (%zu/%zu game addresses found)", "功能：全部可用（找到 %zu/%zu 个游戏地址）"},
    {"Features: %zu/%zu game addresses found, features that need the others are disabled", "功能：找到 %zu/%zu 个游戏地址，依赖其余地址的功能已禁用"},
    {"Scripts: %zu", "脚本：%zu"},
    {"(%lld with errors, see Scripts)", "（%lld 个有错误，见「脚本」）"},
    {"   Plugins: %zu", "   插件：%zu"},
    {"(%lld failed, see Plugins)", "（%lld 个失败，见「插件」）"},
    {"FPS: %.1f", "帧率：%.1f"},
    {"Show developer tabs (Anchors, Hooks, Entities, Camera)", "显示开发者页签（锚点、钩子、实体、相机）"},
    {"Set DeveloperMode=1 under [Debug] in nierframework/config.ini to show them at startup.", "启动时即显示：在 nierframework/config.ini 的 [Debug] 下设置 DeveloperMode=1。"},
    {"mid", "中段"},
    {"inline", "内联"},

    // ---- PlayerPanel.cpp ----
    {"idle", "待机"},
    {"moving", "移动中"},
    {"running", "奔跑中"},
    {"jumping", "跳跃中"},
    {"falling", "下落中"},
    {"light attack", "轻攻击"},
    {"evading", "闪避中"},
    {"heavy attack", "重攻击"},
    {"No player right now (menu, loading or cutscene).", "当前没有玩家角色（菜单、加载或过场动画中）。"},
    {"Why?", "查看原因"},
    {"Character", "角色"},
    {"Level", "等级"},
    {"HP", "生命值"},
    {"Experience", "经验值"},
    {"Money", "金钱"},
    {"Weapons", "武器"},
    {"Pods", "辅助机"},
    {"Cheats", "作弊"},
    {"Flashlight", "手电筒"},
    {"Position", "位置"},
    {"Facing", "朝向"},
    {"Doing", "当前动作"},
    {"Set {}: light {}, heavy {}{}", "套装 {}：轻攻击 {}，重攻击 {}{}"},
    {"empty", "空"},
    {"  (active)", "  （当前）"},
    {"no program", "无程序"},
    {" Lv{}", " 等级{}"},
    {"Pod {}", "辅助机 {}"},
    {"%s  (active)", "%s  （当前）"},
    {"Skin: %s (%d)", "涂装：%s (%d)"},
    {"Skin: default", "涂装：默认"},
    {"God mode", "无敌模式"},
    {"On##flashlight", "开启##flashlight"},
    {"%.1f deg", "%.1f 度"},
    {"state %u", "状态 %u"},
    {"Lua: nier.get_player(), nier.player.*. C: get_player_info, player_*.", "Lua: nier.get_player(), nier.player.*。C: get_player_info, player_*。"},
    {"Advanced: raw fields", "高级：原始字段"},

    // ---- GamePanel.cpp ----
    {"Loading flag unavailable (LoadingFlag anchor)", "加载标志不可用（LoadingFlag 锚点）"},
    {"Loading: %s", "加载中：%s"},
    {"yes", "是"},
    {"no", "否"},
    {"Pause menu: %s", "暂停菜单：%s"},
    {"open", "已打开"},
    {"closed", "已关闭"},
    {"Pause state unavailable (PauseState anchor)", "暂停状态不可用（PauseState 锚点）"},
    {"Character speed", "角色速度"},
    {"Reset (1.0)", "重置 (1.0)"},
    {"Character speed (speed category 0): player and enemies; camera/world unaffected. Effective this frame: %.3f. Lua: nier.game.get_speed / set_speed.", "角色速度（速度类别 0）：作用于玩家和敌人，相机/世界不受影响。本帧实际生效值：%.3f。Lua: nier.game.get_speed / set_speed。"},
    {"Character speed unavailable (SpeedManager anchor)", "角色速度不可用（SpeedManager 锚点）"},
    {"Advanced: game flag words", "高级：游戏标志字"},
    {"What the game's MiscState.<GROUP>_CK script functions read. Lua: nier.game.flag / flags / set_flag.", "游戏 MiscState.<GROUP>_CK 脚本函数读取的标志。Lua: nier.game.flag / flags / set_flag。"},
    {"Observed: STP %u = loading, GAME %u = talking to an NPC.", "实测：STP %u = 加载中，GAME %u = 与 NPC 对话中。"},
    {"%-4s (%3u bits):", "%-4s (%3u 位)："},
    {"Script-function table not available yet (ScriptFunctions anchor / game still starting).", "脚本函数表尚不可用（ScriptFunctions 锚点 / 游戏仍在启动）。"},
    {"%zu functions, %zu callable from Lua with entity:call(name, ...)", "%zu 个函数，其中 %zu 个可在 Lua 中用 entity:call(name, ...) 调用"},
    {"filter (e.g. Pl0000.set, MiscState)", "筛选（例如 Pl0000.set、MiscState）"},
    {"Callable only", "仅可调用"},
    {"Signature", "签名"},
    {"Owner", "所属"},
    {"system (n/a)", "系统（不适用）"},
    {"args n/a", "参数不适用"},

    // ---- CameraPanel.cpp ----
    {"%9.3f rad (%.1f deg)", "%9.3f 弧度 (%.1f 度)"},
    {"Mode (+390)", "模式 (+390)"},
    {"Position (+F0)", "位置 (+F0)"},
    {"Target (+100)", "目标 (+100)"},
    {"Position (+140)", "位置 (+140)"},
    {"Target (+150)", "目标 (+150)"},
    {"Position (+310)", "位置 (+310)"},
    {"Target (+320)", "目标 (+320)"},
    {"Distance (+134)", "距离 (+134)"},
    {"Desired (+3B0)", "期望值 (+3B0)"},
    {"Wall push (+550)", "墙体推挤 (+550)"},
    {"Pitch (+3F0)", "俯仰 (+3F0)"},
    {"Yaw (+3F4)", "偏航 (+3F4)"},
    {"CameraUpdate hook not installed (see the Anchors tab / log).", "CameraUpdate 钩子未安装（见「锚点」页签 / 日志）。"},
    {"CameraUpdate: %.1f calls/s  tid %u  (total %llu)", "CameraUpdate: %.1f 次/秒  tid %u  （累计 %llu）"},
    {"(== global cCameraGame)", "（== 全局 cCameraGame）"},
    {"(NOT the global object)", "（不是全局对象）"},
    {"Rewrite by %s: paused (%s)", "由 %s 重写：已暂停（%s）"},
    {"Rewrite by %s: active", "由 %s 重写：生效中"},
    {"No rewrite requested (experiment off, no script offset).", "未请求重写（实验未开启，且脚本没有设置偏移）。"},
    {"Enable experiment (overrides scripts)", "启用实验（覆盖脚本设置）"},
    {"Rewrite these copies after the game's update:", "在游戏更新后重写以下副本："},
    {"Distance scale", "距离倍率"},
    {"Shoulder (m)", "肩部偏移（米）"},
    {"Height (m)", "高度（米）"},
    {"Pitch (deg)", "俯仰（度）"},
    {"Yaw (deg)", "偏航（度）"},
    {"Shift target too", "同时平移目标点"},
    {"Reset", "重置"},
    {"The game's own values are restored before each update, so the rewrite only affects", "每次更新前都会先恢复游戏自身的数值，因此重写只影响"},
    {"rendering and does not compound. +140/+150 is the copy the renderer uses.", "渲染且不会累积叠加。+140/+150 是渲染器实际使用的副本。"},
    {"Paused automatically outside gameplay (camera mode != 0, no player, camera cuts).", "非游玩状态下自动暂停（相机模式 != 0、无玩家、镜头切换时）。"},
    {"CameraGame anchor unavailable.", "CameraGame 锚点不可用。"},
    {"Live values", "实时数值"},
    {"Experiment (camera rewrite)", "实验（相机重写）"},

    // ---- EntityExplorer.cpp ----
    {"All", "全部"},
    {"With behavior", "有行为对象"},
    {"Characters (BehaviorAppBase)", "角色 (BehaviorAppBase)"},
    {"Players (Pl0000)", "玩家 (Pl0000)"},
    {"Enemies (EmBase)", "敌人 (EmBase)"},
    {"NPCs (NPC)", "NPC (NPC)"},
    {"Animals (BaAnimal)", "动物 (BaAnimal)"},
    {"Other classes", "其他类"},
    {"No behavior", "无行为对象"},
    {"EntityList unavailable (anchor failed or not allocated yet)", "EntityList 不可用（锚点失败或尚未分配）"},
    {"Category", "类别"},
    {"Filter (name or class)", "筛选（名称或类）"},
    {"%zu shown / %zu entities (game counter: %u)", "显示 %zu / 共 %zu 个实体（游戏计数：%u）"},

    // ---- EntityDetails.cpp ----
    {"%s  (handle %08X)", "%s  （句柄 %08X）"},
    {"Entity: %llX", "实体: %llX"},
    {"No behavior object", "没有行为对象"},
    {"  Behavior: %llX", "  行为对象: %llX"},
    {"Behavior has no readable RTTI", "行为对象没有可读的 RTTI"},
    {"Class: %s", "类：%s"},
    {"getHp(): waiting for the game thread (tick source: %s)", "getHp()：等待游戏线程中（tick 来源：%s）"},
    {"Field", "字段"},
    {"Offset", "偏移"},
    {"Value", "数值"},
    {"unreadable", "无法读取"},
    {"self-check OK", "自检通过"},
    {"self-check FAIL", "自检失败"},
    {"validated", "已验证"},
    {"unverified", "未验证"},

    // ---- AnchorsPanel.cpp ----
    {"Resolving anchors...", "正在解析锚点……"},
    {"%zu / %zu anchors OK", "%zu / %zu 个锚点正常"},
    {"Verifying...", "校验中……"},
    {"Verify all strategies", "校验全部策略"},
    {"Hover a row for details. Full report in log.txt.", "悬停在行上查看详情，完整报告见 log.txt。"},
    {"Via", "策略"},
    {"OK", "正常"},
    {"OK*", "正常*"},
    {"FAILED", "失败"},
    {"Address: 0x%llX", "地址: 0x%llX"},
    {"Strategies: %zu  (%.1f ms)", "策略数: %zu  （%.1f 毫秒）"},
    {"Verification: %s", "校验结果: %s"},
    {"all strategies agree", "所有策略一致"},
    {"MISMATCH", "不一致"},

    // ---- LogConsole.cpp ----
    {"Clear", "清空"},
    {"Auto-scroll", "自动滚动"},
    {"Filter", "筛选"},

    // ---- PluginsPanel.cpp ----
    {"%zu plugin(s) - folders: nierframework/plugins and YoRHa Protocol mods (API %d.%d)", "%zu 个插件 - 目录：nierframework/plugins 与 YoRHa Protocol 模组（API %d.%d）"},
    {"[ok] %s", "[正常] %s"},
    {"[failed] %s: %s", "[失败] %s：%s"},
    {"(YoRHa Protocol mod: %s)", "（YoRHa Protocol 模组：%s）"},
    {"Plugin UI (on_draw_ui)", "插件界面 (on_draw_ui)"},

    // ---- ScriptsPanel.cpp ----
    {"callback disabled", "回调已禁用"},
    {"load error", "加载错误"},
    {"Reload scripts", "重新加载脚本"},
    {"%zu script(s), %lld with errors - folders: nierframework/autorun and YoRHa Protocol mods", "%zu 个脚本，%lld 个有错误 - 目录：nierframework/autorun 与 YoRHa Protocol 模组"},
    {"Loaded files", "已加载文件"},
};

const std::unordered_map<std::string_view, std::string_view>& table() {
    static const std::unordered_map<std::string_view, std::string_view> map = [] {
        std::unordered_map<std::string_view, std::string_view> m;
        for (const auto& e : kZh) {
            m.emplace(e.en, e.zh);
        }
        return m;
    }();
    return map;
}
} // namespace

void init(bool chinese) {
    g_chinese = chinese;
}

bool chinese() {
    return g_chinese;
}

const char* tr(const char* en) {
    if (!g_chinese || en == nullptr) {
        return en;
    }
    const auto& m = table();
    const auto it = m.find(std::string_view{en});
    return it != m.end() ? it->second.data() : en;
}
} // namespace nierfw::i18n