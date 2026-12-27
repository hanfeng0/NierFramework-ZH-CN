// nierfw-tests: unit tests for game-independent code. Exit code 0 = all passed.

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include <Windows.h>
#include <Xinput.h>

#include <spdlog/sinks/null_sink.h>
#include <spdlog/spdlog.h>

#include "core/EventBus.hpp"
#include "core/Gamepad.hpp"
#include "core/Keys.hpp"
#include "core/Memory.hpp"
#include "core/ModSettings.hpp"
#include "core/ScriptFunctionTable.hpp"
#include "core/YorhaMods.hpp"
#include "nierframework/API.h"
#include "sdk/Enums.hpp"
#include "sdk/MemoryPools.hpp"
#include "sdk/MotFile.hpp"
#include "sdk/Rtti.hpp"
#include "sdk/ScriptSignature.hpp"
#include "sdk/Skeleton.hpp"

namespace {
int g_failed = 0;
int g_passed = 0;

void check(bool ok, const char* what) {
    if (ok) {
        ++g_passed;
    } else {
        ++g_failed;
        std::printf("  FAIL  %s\n", what);
    }
}

void test_crc32() {
    using nierfw::core::script_table::crc32;
    check(crc32("123456789") == 0xCBF43926u, "crc32 standard check value");
    check(crc32("") == 0u, "crc32 of empty string");
    check(crc32("BehaviorAppBase.getHp") != crc32("BehaviorAppBase.getHpMax"), "crc32 distinguishes names");
}

void test_undecorate() {
    using nierfw::sdk::rtti::undecorate;
    check(undecorate(".?AVPl0000@@") == "Pl0000", "undecorate class");
    check(undecorate(".?AUFoo@@") == "Foo", "undecorate struct");
    check(undecorate(".?AVStateGet@layout_obj@app@@") == "app::layout_obj::StateGet", "undecorate namespaces");
    check(undecorate(".?AVcCameraBase@Fw@@") == "Fw::cCameraBase", "undecorate one namespace");
    check(undecorate(".?AV?$Foo@H@@") == ".?AV?$Foo@H@@", "templates left as-is");
    check(undecorate("garbage") == "garbage", "non-RTTI left as-is");
}

void test_safe_read() {
    using nierfw::mem::safe_read;
    int value = 1234;
    check(safe_read<int>(reinterpret_cast<uintptr_t>(&value)).value_or(0) == 1234, "safe_read valid address");
    check(!safe_read<int>(0).has_value(), "safe_read null");
    check(!safe_read<int>(0x10).has_value(), "safe_read unmapped low address");
    check(!safe_read<uint64_t>(0xFFFF800000000000ull).has_value(), "safe_read kernel address");
}

void test_event_bus() {
    using nierfw::core::EventBus;
    auto& bus = EventBus::get();

    int updates = 0;
    uint32_t spawned = 0;
    const auto a = bus.on_update([&] { ++updates; });
    const auto b = bus.on_update([] { throw std::runtime_error{"boom"}; }); // must not stop dispatch
    const auto c = bus.on_entity_spawn([&](uint32_t h, uintptr_t) { spawned = h; });

    bus.dispatch_update();
    bus.dispatch_update();
    bus.dispatch_entity_spawn(0x01000C00, 0x1234);
    check(updates == 2, "on_update dispatched twice (despite a throwing subscriber)");
    check(spawned == 0x01000C00, "on_entity_spawn passes the handle");

    bus.remove(a);
    bus.dispatch_update();
    check(updates == 2, "removed subscriber no longer called");

    // A subscriber that subscribes during dispatch must not invalidate the dispatch.
    int late = 0;
    const auto d = bus.on_update([&] { bus.on_update([&] { ++late; }); });
    bus.dispatch_update();
    check(late == 0, "subscriber added during dispatch runs from the next dispatch");
    bus.dispatch_update();
    check(late >= 1, "subscriber added during dispatch runs later");

    bus.remove(b);
    bus.remove(c);
    bus.remove(d);
}
} // namespace

// Real RTTI names of script-function nodes (build 0x6AC89519).
void test_script_signature() {
    using namespace nierfw::sdk::script;
    const auto sig = [](const char* s) { return parse_puid_class_call(s); };

    auto a = sig(".?AV?$PuidClassCall2@VBehaviorAppBase@@P81@EBAHXZ@detail@hap@@");
    check(a && a->owner == "BehaviorAppBase" && a->ret.type == Type::Int32 && a->args.empty() && a->is_const, "sig: int () const");
    check(a && a->format("BehaviorAppBase.getHp") == "int BehaviorAppBase.getHp() const", "sig: format");
    check(a && a->callable(), "sig: int () callable");

    auto b = sig(".?AV?$PuidClassCall2@VBg4021@@P81@EAAXHMMH@Z@detail@hap@@");
    check(b && b->ret.type == Type::Void && b->args.size() == 4 && b->args[1].type == Type::Float && b->args[3].type == Type::Int32,
        "sig: void (int, float, float, int)");
    check(b && b->callable() && !b->is_const, "sig: 4 args callable");

    auto c = sig(".?AV?$PuidClassCall2@VMiscState@hap@@P812@EAAXAEBV?$HashedString@UAllocator@StringSystem@sys@@@lib@@M@Z@detail@hap@@");
    check(c && c->owner == "hap::MiscState" && c->args.size() == 2 && c->args[0].type == Type::Other && c->args[1].type == Type::Float,
        "sig: (const HashedString&, float)");
    check(c && c->args[0].text == "const lib::HashedString<sys::StringSystem::Allocator>&", "sig: template ref text");
    check(c && !c->callable(), "sig: reference arg not callable");

    auto d = sig(".?AV?$PuidClassCall2@VMiscState@hap@@P812@EBAHW4STA_FLAG@@@Z@detail@hap@@");
    check(d && d->args.size() == 1 && d->args[0].type == Type::Enum && d->args[0].text == "STA_FLAG" && d->callable(), "sig: enum arg");

    auto e = sig(".?AV?$PuidClassCall2@VBehavior@@P8cObj@@EBAHXZ@detail@hap@@");
    check(e && e->owner == "Behavior" && e->declared_in == "cObj", "sig: method declared in base class");

    auto f = sig(".?AV?$PuidClassCall2@VPl0000@@P81@EAAXAEBVcVec4@Hw@@0@Z@detail@hap@@");
    check(f && f->args.size() == 2 && f->args[1].text == "const Hw::cVec4&", "sig: argument back-reference");
    check(f && f->args[0].type == Type::Vec4Ref && f->args[1].type == Type::Vec4Ref && f->callable(), "sig: const cVec4& args callable");
    auto f2 = sig(".?AV?$PuidClassCall2@VPl0000@@P81@EAAXPEAVcVec4@Hw@@@Z@detail@hap@@");
    check(f2 && f2->args.size() == 1 && f2->args[0].type == Type::Other && !f2->callable(), "sig: non-const cVec4* not callable");

    auto g = sig(".?AV?$PuidClassCall2@VMiscState@hap@@P812@EBA?B_NH@Z@detail@hap@@");
    check(g && g->ret.type == Type::Bool && g->ret.text == "const bool" && g->callable(), "sig: const bool return");

    auto h = sig(".?AV?$PuidClassCall2@VSceneStateSystem@scene_state@hap@@P8123@EAAXXZ@detail@hap@@");
    check(h && h->owner == "hap::scene_state::SceneStateSystem" && h->declared_in == "hap::scene_state::SceneStateSystem", "sig: nested namespace");

    auto i = sig(".?AV?$PuidClassCall2@VRouteAction@hap@@P812@EBA?AVcVec4@Hw@@H@Z@detail@hap@@");
    check(i && i->ret.type == Type::Other && !i->callable(), "sig: class returned by value not callable");

    check(!sig(".?AVPl0000@@"), "sig: not a PuidClassCall2");
    check(!sig(".?AV?$PuidClassCall2@VPl0000@@P81@EAAXQ@Z@detail@hap@@"), "sig: unknown type code rejected");
}

// Bone-id map in the game's 3-level layout: ids 0x000..0x00F, 0x012, 0xC21 (see sdk/Skeleton.hpp).
void test_skeleton_lookup() {
    using namespace nierfw::sdk::skeleton;
    std::vector<uint16_t> map(96, MAP_NONE);
    map[0x0] = 16;       // ids 0x0XX -> level 2 at 16
    map[0xC] = 32;       // ids 0xCXX -> level 2 at 32
    map[16 + 0] = 48;    // ids 0x00X -> level 3 at 48
    map[16 + 1] = 64;    // ids 0x01X -> level 3 at 64
    map[32 + 2] = 80;    // ids 0xC2X -> level 3 at 80
    for (int i = 0; i < 48; ++i) {
        map[48 + i] = INDEX_NONE;
    }
    for (uint16_t i = 0; i < 16; ++i) {
        map[48 + i] = i;  // 0x000..0x00F -> 0..15
    }
    map[64 + 2] = 16;     // 0x012 -> 16
    map[80 + 1] = 17;     // 0xC21 -> 17
    map[80 + 3] = 99;     // 0xC23 -> out of range
    const auto read = [&](uint32_t i) -> std::optional<uint16_t> {
        return i < map.size() ? std::optional<uint16_t>{map[i]} : std::nullopt;
    };

    check(lookup(read, 0x000, 18) == 0u, "bone lookup id 0");
    check(lookup(read, 0x00F, 18) == 15u, "bone lookup id 0xF");
    check(lookup(read, 0x012, 18) == 16u, "bone lookup second level-2 slot");
    check(lookup(read, 0xC21, 18) == 17u, "bone lookup high id");
    check(!lookup(read, 0x011, 18), "bone lookup empty level-3 entry");
    check(!lookup(read, 0x100, 18), "bone lookup empty level-1 entry");
    check(!lookup(read, 0xC31, 18), "bone lookup empty level-2 entry");
    check(!lookup(read, 0xC23, 18), "bone lookup index >= count");
    check(!lookup(read, 0x1000, 18), "bone lookup id above 0xFFF");
    check(!lookup(read, 0x012, 16), "bone lookup respects count");

    const auto all = walk(read, 18);
    check(all.size() == 18, "bone walk finds every bone");
    check(all.size() == 18 && all.front().id == 0 && all[16].id == 0x012 && all.back().id == 0xC21 && all.back().index == 17,
          "bone walk sorted by id with indices");
    bool same = true;
    for (const auto& b : all) {
        same = same && lookup(read, b.id, 18) == b.index;
    }
    check(same, "bone walk agrees with lookup");
}

// The C header repeats sdk/Enums.hpp: every named value must exist in both with the same number.
void test_enums() {
    namespace en = nierfw::sdk::enums;
    struct Pair {
        std::span<const en::Named> table;
        const char* name;
        int32_t c_value;
    };
    const Pair pairs[] = {
        {en::action, "IDLE", NIERFW_ACTION_IDLE},
        {en::action, "MOVE", NIERFW_ACTION_MOVE},
        {en::action, "RUN", NIERFW_ACTION_RUN},
        {en::action, "JUMP", NIERFW_ACTION_JUMP},
        {en::action, "FALL", NIERFW_ACTION_FALL},
        {en::action, "LIGHT_ATTACK", NIERFW_ACTION_LIGHT_ATTACK},
        {en::action, "EVADE", NIERFW_ACTION_EVADE},
        {en::action, "HEAVY_ATTACK", NIERFW_ACTION_HEAVY_ATTACK},
        {en::action, "LADDER", NIERFW_ACTION_LADDER},
        {en::action, "HACKING", NIERFW_ACTION_HACKING},
        {en::action, "FLIGHT_UNIT", NIERFW_ACTION_FLIGHT_UNIT},
        {en::action, "POD_MOVE", NIERFW_ACTION_POD_MOVE},
        {en::ladder, "GRAB", NIERFW_LADDER_GRAB},
        {en::ladder, "HANG", NIERFW_LADDER_HANG},
        {en::ladder, "CLIMB", NIERFW_LADDER_CLIMB},
        {en::ladder, "LAST_STEP_TOP", NIERFW_LADDER_LAST_STEP_TOP},
        {en::camera_mode, "NORMAL", NIERFW_CAMERA_MODE_NORMAL},
        {en::camera_mode, "SIDE_VIEW", NIERFW_CAMERA_MODE_SIDE_VIEW},
        {en::speed, "SCENE", NIERFW_SPEED_SCENE},
        {en::speed, "PLAYER", NIERFW_SPEED_PLAYER},
        {en::speed, "ENEMY", NIERFW_SPEED_ENEMY},
        {en::speed, "OTHER", NIERFW_SPEED_OTHER},
    };
    for (const auto& p : pairs) {
        bool found = false;
        for (const auto& n : p.table) {
            found = found || (n.name == p.name && n.value == p.c_value);
        }
        check(found, p.name);
    }
    const size_t counted = std::size(en::action) + std::size(en::ladder) + std::size(en::camera_mode) + std::size(en::speed);
    check(counted == std::size(pairs), "every sdk/Enums.hpp value has a NIERFW_ define (update API.h and this test)");
    check(en::name_of(en::action, 59) == std::optional<std::string_view>{"LADDER"}, "enum name lookup");
    check(!en::name_of(en::action, 12345), "enum name lookup of an unknown value");
}

// nier.weapon / nier.quest: unique ids, and names a script can write (UPPER_CASE, not starting with a digit).
void test_weapon_quest_names() {
    namespace en = nierfw::sdk::enums;
    const auto valid = [](std::span<const en::Named> table) {
        for (const auto& a : table) {
            if (a.name.empty() || (a.name[0] >= '0' && a.name[0] <= '9') ||
                a.name.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") != std::string_view::npos) {
                return false;
            }
            for (const auto& b : table) {
                if (&a != &b && (a.name == b.name || a.value == b.value)) {
                    return false;
                }
            }
        }
        return true;
    };
    check(valid(en::weapon) && std::size(en::weapon) == 40, "weapon names");
    check(valid(en::quest) && std::size(en::quest) == 65, "quest names");
    check(!en::name_of(en::quest, 70) && !en::name_of(en::quest, 131) && !en::name_of(en::quest, 470), "unused quests left out");
}

void test_flags() {
    namespace en = nierfw::sdk::enums;
    bool unique = true, in_range = true;
    for (const auto& a : en::flag) {
        in_range = in_range && a.bit < (a.group == "STP" ? 256u : (a.group == "STA" ? 128u : 64u));
        for (const auto& b : en::flag) {
            unique = unique && (&a == &b || (a.name != b.name && (a.group != b.group || a.bit != b.bit)));
        }
    }
    check(unique, "flags: names and bits are unique");
    check(in_range, "flags: bits inside their group");
}

void test_mot_file() {
    namespace mot = nierfw::sdk::mot;
    std::vector<uint8_t> f(mot::HEADER_SIZE + 2 * mot::RECORD_SIZE);
    const auto put = [&](size_t at, auto v) { std::memcpy(f.data() + at, &v, sizeof(v)); };
    std::memcpy(f.data(), "mot", 4);
    put(4, mot::VERSION);
    put(0x0A, uint16_t{61});
    put(0x0C, uint32_t{mot::HEADER_SIZE});
    put(0x10, uint32_t{2});
    std::memcpy(f.data() + 0x18, "pl0000_0009", 11);
    const auto info = mot::parse(f);
    check(info && info->name == "pl0000_0009" && info->frames == 61 && info->records == 2, "mot: header");
    put(0x10, uint32_t{3});
    check(!mot::parse(f), "mot: records outside the file rejected");
    put(0x10, uint32_t{0xFFFFFFFF});
    check(!mot::parse(f), "mot: huge record count rejected");
    put(0x10, uint32_t{2});
    put(4, uint32_t{1});
    check(!mot::parse(f), "mot: other version rejected");
    check(!mot::parse(std::vector<uint8_t>(8)), "mot: short file rejected");
}

void test_mod_settings() {
    namespace ms = nierfw::core::mod_settings;
    int published = 0;
    ms::set_publisher([&](ms::Card&) { ++published; });
    const auto make = [] {
        std::vector<ms::OptionDesc> d(4);
        d[0] = {.kind = ms::Kind::Switch, .key = "on", .name = "On", .initial = 1.0f};
        d[1] = {.kind = ms::Kind::Slider, .key = "x", .name = "X", .min = 0.0f, .max = 2.0f, .step = 0.1f, .initial = 5.0f};
        d[2] = {.kind = ms::Kind::Choice, .key = "c", .name = "C", .choices = {"a", "b"}};
        d[3] = {.kind = ms::Kind::Button, .key = "b", .name = "B"};
        return d;
    };
    auto* card = ms::add("a.lua", "A", "", make());
    check(card != nullptr && published == 1, "settings: a new card is published");
    check(ms::value(*card->options[1]) == 2.0f, "settings: initial value clamped");
    check(ms::add("b.lua", "A", "", make()) == nullptr, "settings: duplicate title rejected");

    ms::change(*card->options[1], 0.5f);
    ms::change(*card->options[1], 0.7f);
    ms::change(*card->options[0], 1.0f); // unchanged
    ms::change(*card->options[2], 9.0f);
    ms::change(*card->options[3], 1.0f);
    ms::change(*card->options[3], 1.0f);
    const auto changes = ms::take_changes();
    check(changes.size() == 4 && changes[0].value == 0.7f && changes[1].value == 1.0f, "settings: changes merged, buttons counted");
    check(ms::take_changes().empty(), "settings: changes taken once");

    ms::deactivate_all();
    ms::change(*card->options[0], 0.0f);
    check(ms::take_changes().empty() && ms::active_cards().empty(), "settings: inactive cards ignore menus");
    check(ms::add("a.lua", "A", "", make()) == card && published == 1, "settings: a reloaded card is reused");
    ms::deactivate_all();
    auto other = make();
    other.pop_back();
    check(ms::add("a.lua", "A", "", other) != card && published == 2, "settings: changed options make a new card");
    ms::deactivate_all();
    ms::set_publisher({});
}

// Synthetic MemoryPoolSetup: two roots (one in the first root's instruction order) and three pools.
void test_memory_pools() {
    namespace mp = nierfw::sdk::memory_pools;
    std::vector<uint8_t> buf(0x400, 0xCC);
    const auto base = reinterpret_cast<uintptr_t>(buf.data());
    size_t at = 0;
    const auto emit = [&](std::initializer_list<uint8_t> bytes) {
        for (const auto b : bytes) {
            buf[at++] = b;
        }
    };
    const auto rel = [&](size_t target, size_t insn_len) {
        const auto v = static_cast<int32_t>(static_cast<int64_t>(target) - static_cast<int64_t>(at + insn_len));
        std::memcpy(&buf[at + insn_len - 4], &v, 4);
    };
    const auto lea = [&](uint8_t rex, uint8_t modrm, size_t target) {
        emit({rex, 0x8D, modrm, 0, 0, 0, 0});
        at -= 7;
        rel(target, 7);
        at += 7;
    };
    const auto mov_edx = [&](uint32_t v) {
        emit({0xBA, 0, 0, 0, 0});
        std::memcpy(&buf[at - 4], &v, 4);
    };
    const auto call = [&](size_t target) {
        emit({0xE8, 0, 0, 0, 0});
        at -= 5;
        rel(target, 5);
        at += 5;
    };
    const auto name = [&](size_t off, const char* text) { std::memcpy(&buf[off], text, std::strlen(text) + 1); };
    name(0x300, "ROOT A");
    name(0x310, "ROOT B");
    name(0x320, "A1");
    name(0x330, "A2");
    name(0x340, "B1");
    const size_t obj_a = 0x380, obj_b = 0x390, create_root = 0x3F0, create_pool = 0x3F8;

    lea(0x4C, 0x0D, 0x300); // ROOT A: lea r9 / xor r8d, r8d / mov edx / lea rcx / call
    emit({0x45, 0x33, 0xC0});
    mov_edx(0x01000000);
    lea(0x48, 0x0D, obj_a);
    call(create_root);
    emit({0x85, 0xC0});     // test eax, eax (in between, like the game's checks)
    lea(0x4C, 0x0D, 0x310); // ROOT B: lea r9 / mov edx / mov r8d, 1 / lea rcx / call
    mov_edx(0x02000000);
    emit({0x41, 0xB8, 1, 0, 0, 0});
    lea(0x48, 0x0D, obj_b);
    call(create_root);
    const auto pool = [&](size_t nm, uint32_t size, size_t parent, size_t obj) {
        lea(0x4C, 0x0D, nm);
        mov_edx(size);
        lea(0x4C, 0x05, parent);
        lea(0x48, 0x0D, obj);
        call(create_pool);
    };
    pool(0x320, 0x00800000, obj_a, 0x3A0);
    pool(0x330, 0x00800000, obj_a, 0x3A8);
    pool(0x340, 0x02000000, obj_b, 0x3B0);

    std::string error{};
    const auto pools = mp::parse(base, base + 0x200, &error);
    check(pools.size() == 5 && error.empty(), "memory pools: 2 roots + 3 pools parsed");
    if (pools.size() != 5) {
        return;
    }
    check(pools[0].root && pools[0].name == "ROOT A" && pools[0].size == 0x01000000, "memory pools: root in the first root's order");
    check(pools[1].root && pools[1].name == "ROOT B", "memory pools: root with mov r8d");
    check(!pools[2].root && pools[2].parent == base + obj_a && pools[4].parent == base + obj_b, "memory pools: pools point at their root");
    check(*reinterpret_cast<const uint32_t*>(pools[3].size_site) == 0x00800000, "memory pools: size site is the imm32");

    auto plan = mp::plan(pools, {{"A1", 12.0}});
    check(plan.patches.size() == 2 && plan.warnings.empty(), "memory pools: one pool + its root");
    if (plan.patches.size() == 2) {
        check(plan.patches[0].name == "A1" && plan.patches[0].new_size == 0x00C00000, "memory pools: pool grows");
        check(plan.patches[1].name == "ROOT A" && plan.patches[1].new_size == 0x01400000, "memory pools: root grows by the same amount");
    }
    plan = mp::plan(pools, {{"A1", 8.01}, {"A2", 9.0}});
    check(plan.patches.size() == 3 && plan.patches[0].new_size == 0x00810000, "memory pools: rounded up to 64 KB");
    if (plan.patches.size() == 3) {
        check(plan.patches[2].new_size == 0x01000000 + 0x10000 + 0x100000, "memory pools: root grows by the sum of its pools");
    }
    plan = mp::plan(pools, {{"A1", 4.0}, {"ROOT B", 100.0}, {"NOPE", 10.0}});
    check(plan.patches.empty() && plan.warnings.size() == 3, "memory pools: smaller / root / unknown requests ignored");
    plan = mp::plan(pools, {{"A1", 4090.0}, {"B1", 64.0}});
    check(plan.patches.size() == 2 && plan.patches[0].name == "B1" && plan.warnings.size() == 1, "memory pools: a root over 4 GB is refused");
    check(mp::plan(pools, mp::limit_break_preset()).warnings.size() == 8, "memory pools: preset names unknown in the synthetic code");

    check(mp::parse(base + 0x200, base + 0x300, nullptr).empty(), "memory pools: nothing found -> empty");

    pool(0x320, 0x00100000, 0x3C0, 0x3B8); // a pool whose parent is not a root
    check(mp::parse(base, base + 0x200, &error).empty() && !error.empty(), "memory pools: pool of an unknown root -> empty");
}

void test_gamepad() {
    namespace gp = nierfw::core::gamepad;
    auto s = gp::stick(0, 0, gp::left_deadzone);
    check(s.x == 0.0f && s.y == 0.0f, "gamepad: centered stick = 0");
    s = gp::stick(7000, 0, gp::left_deadzone);
    check(s.x == 0.0f && s.y == 0.0f, "gamepad: inside the deadzone = 0");
    s = gp::stick(32767, 0, gp::left_deadzone);
    check(s.x > 0.999f && s.y == 0.0f, "gamepad: full right = 1");
    s = gp::stick(0, -32768, gp::left_deadzone);
    check(s.y < -0.999f && s.y >= -1.0f, "gamepad: full down = -1, clamped");
    s = gp::stick(20000, 20000, gp::left_deadzone);
    check(s.x > 0.0f && std::abs(s.x - s.y) < 1e-6f && s.x * s.x + s.y * s.y <= 1.0001f, "gamepad: diagonal keeps direction, length <= 1");
    check(gp::trigger(0) == 0.0f && gp::trigger(30) == 0.0f && gp::trigger(255) == 1.0f, "gamepad: trigger threshold / full");
    gp::Raw raw{};
    raw.buttons = 0x1000 | 0x0040; // A + left stick click
    raw.rt = 200;
    raw.lt = 100;
    check(gp::held(raw, "a") && gp::held(raw, "ls") && !gp::held(raw, "b"), "gamepad: button bits by name");
    check(gp::held(raw, "rt") && !gp::held(raw, "lt"), "gamepad: triggers count as held past half");
    check(!gp::held(raw, "nope"), "gamepad: unknown name never held");
}

void test_keys() {
    namespace kb = nierfw::core::keys;
    struct Expect {
        const char* name;
        int vk;
    };
    const Expect expected[] = {{"F9", VK_F9}, {"SPACE", VK_SPACE}, {"CTRL", VK_CONTROL}, {"ALT", VK_MENU}, {"ESC", VK_ESCAPE},
        {"INSERT", VK_INSERT}, {"PAGE_UP", VK_PRIOR}, {"LEFT", VK_LEFT}, {"NUM_0", VK_NUMPAD0}, {"F24", VK_F24},
        {"LSHIFT", VK_LSHIFT}, {"MOUSE_X2", VK_XBUTTON2}, {"SEMICOLON", VK_OEM_1}, {"APOSTROPHE", VK_OEM_7},
        {"NUM_DIVIDE", VK_DIVIDE}, {"W", 'W'}, {"7", '7'}, {"D7", '7'}};
    for (const auto& e : expected) {
        const auto v = kb::value_of(e.name);
        check(v && *v == e.vk, e.name);
    }
    check(kb::name_of(VK_ESCAPE) == "ESC", "keys: name_of gives the main name, not an alias");
    check(!kb::name_of(0xFF).has_value(), "keys: unnamed value -> nullopt");
    for (size_t i = 0; i < std::size(kb::keys); ++i) {
        for (size_t j = i + 1; j < std::size(kb::keys); ++j) {
            if (kb::keys[i].name == kb::keys[j].name) {
                check(false, "keys: duplicate name");
            }
        }
    }
    check(kb::messages[0].value == WM_KEYDOWN && kb::messages[1].value == WM_KEYUP && kb::messages[3].value == WM_SYSKEYDOWN,
        "keys: message values");
    namespace gp = nierfw::core::gamepad;
    bool aliases_ok = true;
    for (const auto& a : gp::aliases) {
        gp::Raw all{0xFFFF, 255, 255};
        aliases_ok = aliases_ok && gp::held(all, a.button);
    }
    check(aliases_ok, "gamepad: every alias names a real button");
    check(gp::label("ls") == "L3" && gp::label("lt") == "LT", "gamepad: labels");
    check(XINPUT_GAMEPAD_LEFT_THUMB == 0x0040 && XINPUT_GAMEPAD_A == 0x1000, "gamepad: XInput bit values");
}

// YoRHa Protocol mod folders (mod.toml + disabled_mods.toml), core/YorhaMods.
void test_yorha_mods() {
    namespace ym = nierfw::core::yorha_mods;

    const auto m = ym::parse_manifest("\xEF\xBB\xBF# Pod Pilot\nid = \"pod_pilot\"  # comment\ndisplay_name = 'Pod Pilot'\n"
                                      "version = \" 1.1.0 \"\nrequires = [\n  \"nierframework\", # the framework\n  \"other\",\n]\n");
    check(m.has_value() && m->problem.empty(), "manifest: valid one has no problem");
    check(m && m->id == "pod_pilot" && m->display_name == "Pod Pilot" && m->version == "1.1.0", "manifest: text keys (trimmed, both quotes)");
    check(m && m->required == std::vector<std::string>{"nierframework", "other"}, "manifest: multi-line requires array");

    const auto esc = ym::parse_manifest("id = \"a\\\"b\"\n");
    check(esc && esc->id == "a\"b", "manifest: escaped quote");
    check(!ym::parse_manifest("id = = 1"), "manifest: broken TOML is unreadable");
    check(!ym::parse_manifest("id = \"x"), "manifest: unterminated string is unreadable");
    check(!ym::parse_manifest("id = \"x\" version = \"1\""), "manifest: two values on one line");

    // What makes the host skip a mod (same rules as the launcher's manifest check).
    const auto unknown = ym::parse_manifest("id = \"a\"\ndescription = \"x\"\n");
    check(unknown && unknown->problem.find("description") != std::string::npos, "manifest: unknown key is a problem");
    const auto wrong = ym::parse_manifest("id = \"a\"\nversion = 1.0\n");
    check(wrong && wrong->problem.find("version") != std::string::npos, "manifest: number version is a wrong type");
    const auto wrong_list = ym::parse_manifest("id = \"a\"\nrequires = \"nierframework\"\n");
    check(wrong_list && !wrong_list->problem.empty(), "manifest: requires must be an array");
    const auto mixed = ym::parse_manifest("id = \"a\"\nrequires = [\"b\", 3]\n");
    check(mixed && !mixed->problem.empty(), "manifest: array with a number is a wrong type");
    const auto nested = ym::parse_manifest("[mod]\nid = \"cool\"\n");
    check(nested && !nested->problem.empty(), "manifest: [mod] table is a problem");
    const auto no_id = ym::parse_manifest("display_name = \"x\"\n");
    check(no_id && no_id->problem == "no id", "manifest: missing id");

    const auto disabled = ym::parse_disabled("# header\ndisabled = [\"mods\\\\Alpha/\", \" mods/beta \", \"\"]\n");
    check(disabled == std::vector<std::string>{"mods/Alpha", "mods/beta"}, "disabled: entries normalized, empty dropped");
    check(ym::parse_disabled("disabled = = [").empty(), "disabled: broken file lists nothing");
    check(ym::is_disabled(disabled, "mods/alpha") && ym::is_disabled(disabled, "mods/alpha/nierframework"), "disabled: prefix + case");
    check(!ym::is_disabled(disabled, "mods/alphabet") && !ym::is_disabled(disabled, "mods"), "disabled: segment boundaries");

    check(ym::nams_id("My-Cool Mod") == "my_cool_mod" && ym::nams_id("NierFramework") == "nierframework", "nams_id");

    // scan() on a temporary nams/ folder.
    const auto root = std::filesystem::temp_directory_path() / L"nierfw-tests-yorha";
    std::error_code ec{};
    std::filesystem::remove_all(root, ec);
    const auto write = [&](const std::filesystem::path& rel, const char* text) {
        std::filesystem::create_directories((root / rel).parent_path(), ec);
        std::ofstream{root / rel, std::ios::binary} << text;
    };
    write(L"mods/pod_pilot/mod.toml", "id = \"pod_pilot\"\ndisplay_name = \"Pod Pilot\"\nrequires = [\"NierFramework\"]\n");
    write(L"mods/off/mod.toml", "id = \"off\"\nrequires = [\"nierframework\"]\n");
    write(L"mods/bad/mod.toml", "id = \"bad\"\nrequires = [\"nierframework\"]\nlua = \"yes\"\n");
    write(L"mods/dream/mod.toml", "id = \"dream\"\nplugin = \"dream_plugin.dll\"\n");
    write(L"mods/nierframework/mod.toml", "id = \"nierframework\"\nplugin = \"nierframework.dll\"\n");
    write(L"mods/_hidden/mod.toml", "id = \"hidden\"\nrequires = [\"nierframework\"]\n");
    write(L"mods/no_manifest/readme.txt", "x");
    write(L"disabled_mods.toml", "disabled = [\"mods/off\"]\n");
    const auto mods = ym::scan(root);
    check(mods.size() == 2 && mods[0].folder == "off" && mods[1].folder == "pod_pilot", "scan: only valid framework mods, sorted");
    check(mods.size() == 2 && mods[0].disabled && !mods[1].disabled, "scan: disabled_mods.toml");
    check(mods.size() == 2 && mods[1].label() == "Pod Pilot" && mods[0].label() == "off", "scan: label");
    check(mods.size() == 2 && mods[1].autorun_dir() == root / L"mods/pod_pilot/nierframework/autorun", "scan: autorun dir");
    check(ym::scan(root / L"missing").empty(), "scan: no nams folder");
    std::filesystem::remove_all(root, ec);
}

int main() {
    spdlog::set_default_logger(std::make_shared<spdlog::logger>("tests", std::make_shared<spdlog::sinks::null_sink_mt>()));

    test_crc32();
    test_undecorate();
    test_safe_read();
    test_event_bus();
    test_script_signature();
    test_skeleton_lookup();
    test_enums();
    test_weapon_quest_names();
    test_flags();
    test_mot_file();
    test_mod_settings();
    test_memory_pools();
    test_gamepad();
    test_keys();
    test_yorha_mods();

    std::printf("%d passed, %d failed\n", g_passed, g_failed);
    return g_failed == 0 ? 0 : 1;
}
