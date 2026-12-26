#include <format>
#include <span>
#include <string>

#include "sdk/Enums.hpp"

#include "EnumBindings.hpp"

namespace nierfw::lua {
namespace {
namespace en = sdk::enums;

sol::table named_table(sol::state& lua, std::span<const en::Named> values) {
    auto t = lua.create_table();
    for (const auto& n : values) {
        t[std::string{n.name}] = n.value;
    }
    return t;
}

std::span<const en::Named> table_of(const std::string& kind) {
    if (kind == "action") {
        return en::action;
    }
    if (kind == "ladder") {
        return en::ladder;
    }
    if (kind == "camera_mode") {
        return en::camera_mode;
    }
    if (kind == "speed") {
        return en::speed;
    }
    if (kind == "weapon") {
        return en::weapon;
    }
    if (kind == "quest") {
        return en::quest;
    }
    throw sol::error{std::format("nier.enums.name: unknown kind '{}' (use \"action\", \"ladder\", \"camera_mode\", \"speed\", \"weapon\" or \"quest\")",
                                 kind)};
}
} // namespace

void bind_enums(sol::state& lua, sol::table nier) {
    auto enums = lua.create_table();
    enums["action"] = named_table(lua, en::action);
    enums["ladder"] = named_table(lua, en::ladder);
    enums["camera_mode"] = named_table(lua, en::camera_mode);
    enums["speed"] = named_table(lua, en::speed);

    // nier.enums.flag.TALKING -> { group = "GAME", bit = 24, confirmed = true } (pass it to nier.game.flag / set_flag)
    auto flags = lua.create_table();
    for (const auto& f : en::flag) {
        flags[std::string{f.name}] = lua.create_table_with("group", std::string{f.group}, "bit", f.bit, "confirmed", f.confirmed);
    }
    enums["flag"] = flags;

    // nier.enums.name("action", 59) -> "LADDER" (nil if the value has no name yet)
    enums["name"] = [](const std::string& kind, int32_t value) -> sol::optional<std::string> {
        const auto n = en::name_of(table_of(kind), value);
        return n ? sol::optional<std::string>{std::string{*n}} : sol::nullopt;
    };

    nier["enums"] = enums;
}
} // namespace nierfw::lua
