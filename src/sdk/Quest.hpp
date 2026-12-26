// Side quest progress. Ids and names: sdk/Enums.hpp (enums::quest).
//
// NierFramework reversing (build 0x6AC89519, 2026-12-26), from the game's code: progress is kept as named "scene states"
// ("q120/RUN_1", "q120/DONE", "q120_FIN"...). The active ones are one array (SceneStates anchor) of 0x20-byte entries
// sorted by hash; entry +0x10 = the full name, a string node {+0x20 hash, +0x28 char*}. "Is this quest complete?"
// (QuestIsComplete anchor) looks names built from the quest's key up in that array.
// TODO(reversing): validate live, and find out whether the older states of a quest stay active next to the new one.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace nierfw::sdk::quest {
// Key of a quest in the game's names: 120 -> "q120".
std::string key(int32_t id);
// True if a scene state belongs to a quest: "q120/RUN_1", "q120_FIN" and "q120_1_2/REQ" do for 120, "q120Mail/OPEN" doesn't.
bool owns_state(int32_t id, std::string_view state);

// Every active scene state of any quest. nullopt if the anchor failed. Any thread (read-only).
std::optional<std::vector<std::string>> active_states();

// The game's own test, the one behind the quest completion rate. Game thread only; nullopt for an id that is not in
// enums::quest (the game does not check it) or if unavailable.
std::optional<bool> is_complete(int32_t id);

// Name in the game's language, nullopt if the texts are not loaded.
std::optional<std::string> name(int32_t id);
} // namespace nierfw::sdk::quest
