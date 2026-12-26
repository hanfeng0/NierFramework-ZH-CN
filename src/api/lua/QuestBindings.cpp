#include <format>
#include <string>
#include <vector>

#include "sdk/Enums.hpp"
#include "sdk/Quest.hpp"

#include "LuaUtil.hpp"
#include "QuestBindings.hpp"

namespace nierfw::lua {
namespace {
namespace en = sdk::enums;

void require_quest(std::string_view what, int32_t id) {
    if (!en::name_of(en::quest, id)) {
        throw sol::error{std::format("{}: unknown quest id {} (use nier.quest.AMNESIA, nier.quest.LOST_GIRL, ...)", what, id)};
    }
}

// { id, key, constant, name, states }: `states` = active states of the quest without its key ("RUN_1", "DONE"...).
sol::table quest_table(sol::state_view lua, int32_t id, const std::vector<std::string>& active) {
    const auto key = sdk::quest::key(id);
    auto states = lua.create_table();
    int i = 1;
    for (const auto& s : active) {
        if (sdk::quest::owns_state(id, s)) {
            states[i++] = s.substr(key.size() + 1);
        }
    }
    auto t = lua.create_table_with("id", id, "key", key, "constant", std::string{*en::name_of(en::quest, id)}, "states", states);
    if (const auto name = sdk::quest::name(id)) {
        t["name"] = *name;
    }
    return t;
}
} // namespace

void bind_quest(sol::state& lua, sol::table nier) {
    auto weapon = lua.create_table();
    for (const auto& w : en::weapon) {
        weapon[std::string{w.name}] = w.value;
    }
    nier["weapon"] = weapon;

    auto quest = lua.create_table();
    for (const auto& q : en::quest) {
        quest[std::string{q.name}] = q.value;
    }
    // Progress of one quest, nil if the game's list is unavailable. Any thread.
    quest["get"] = [](int32_t id, sol::this_state ts) -> sol::object {
        require_quest("nier.quest.get", id);
        const auto active = sdk::quest::active_states();
        return active ? sol::object{quest_table(ts, id, *active)} : sol::make_object(ts, sol::lua_nil);
    };
    // Every quest, by id (empty if the game's list is unavailable). Any thread.
    quest["list"] = [](sol::this_state ts) {
        sol::state_view lua{ts};
        auto out = lua.create_table();
        if (const auto active = sdk::quest::active_states()) {
            int i = 1;
            for (const auto& q : en::quest) {
                out[i++] = quest_table(lua, q.value, *active);
            }
        }
        return out;
    };
    // The game's own answer, nil if unavailable. Game thread only.
    quest["is_complete"] = [](int32_t id) -> sol::optional<bool> {
        require_game_thread("nier.quest.is_complete");
        require_quest("nier.quest.is_complete", id);
        const auto done = sdk::quest::is_complete(id);
        return done ? sol::optional<bool>{*done} : sol::nullopt;
    };
    nier["quest"] = quest;
}
} // namespace nierfw::lua
