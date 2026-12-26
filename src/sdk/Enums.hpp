#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

// Named game values exposed to mods (Lua nier.enums.*, C API NIERFW_ACTION_* / NIERFW_LADDER_* / NIERFW_CAMERA_MODE_*).
// Values observed in game or read from the code that uses them (noted per entry). The exceptions are marked TODO(reversing)
// and, for flags, `confirmed = false`: test them before relying on them, then update the note. The C header repeats the numbers and a unit test checks that both agree.
namespace nierfw::sdk::enums {
struct Named {
    std::string_view name;
    int32_t value;
};

// Action of a playable character (Behavior +0x670 = get_player().action_state, entity:get_action()). Player
// characters only: enemies use their own numbering. NierFramework reversing, build 0x6AC89519.
inline constexpr Named action[] = {
    {"IDLE", 0},          // live 2026-12-01
    {"MOVE", 2},          // live (walking)
    {"RUN", 3},           // live
    {"JUMP", 5},          // live
    {"FALL", 11},         // live
    {"LIGHT_ATTACK", 16}, // live
    {"EVADE", 18},        // live
    {"HEAVY_ATTACK", 20}, // live
    {"LADDER", 59},       // live 2026-12-11 (A2): on a ladder, substates in `ladder`
    {"HACKING", 66},      // live 2026-12-11 (A2 in a story hack): hacking minigame; handler +0x4BBFF0 (same for every model)
    {"FLIGHT_UNIT", 132}, // live 2026-12-04: riding the Flight Unit (substate 3)
    {"POD_MOVE", 0xC5},   // from code: Pl0000.startPodMoveMode (+0x4F9120) sets it (player steering the Pod)
};

// action_substate while action == LADDER (live 2026-12-11, A2). 5..8 = getting on from the top and 5/6 also the first
// steps of getting off at the top, so they are left out; jumping off leaves the ladder action.
inline constexpr Named ladder[] = {
    {"GRAB", 0},          // grabbing the ladder from below
    {"HANG", 3},          // holding still
    {"CLIMB", 4},         // climbing up or down
    {"LAST_STEP_TOP", 10}, // last step when getting off at the top
};

// nier.camera.get().mode (cCameraGame +0x390). The framework's camera offset / focus only apply in NORMAL.
inline constexpr Named camera_mode[] = {
    {"NORMAL", 0},    // live: exploration and combat
    {"SIDE_VIEW", 3}, // live 2026-12-11: Pascal's village side-view area camera
};

// Game flags (nier.game.flag): group + bit. Same values as sdk::game::known.
struct Flag {
    std::string_view name;
    std::string_view group; // "STA", "STP", "GAME" or "DISP"
    uint32_t bit;
    bool confirmed;
};
inline constexpr Flag flag[] = {
    {"LOADING", "STP", 176, true}, // live: set during a fast-travel load (with is_loading)
    {"TALKING", "GAME", 24, true}, // live: set while talking to an NPC
    {"EVENT", "STA", 1, true},     // from code: the camera setters (+0x728C70...) ignore requests while it is set

    // TODO(reversing): not confirmed yet. STA = what the game is doing.
    {"PAUSED", "STA", 0, false},
    {"IN_BUNKER", "STA", 9, false},
    {"QTE", "STA", 10, false},
    {"SHOOTING_SECTION", "STA", 19, false},
    {"FAST_TRAVEL", "STA", 24, false},
    {"NOVEL", "STA", 26, false},
    {"MOVIE", "STA", 31, false},
    {"SAVE_DISABLED", "STA", 39, false},
    // TODO(reversing): not confirmed yet. STP = parts of the game that are stopped.
    {"STOP_OBJECTS", "STP", 0, false},
    {"STOP_PLAYER", "STP", 1, false},
    {"STOP_ENEMIES", "STP", 2, false},
    {"STOP_EFFECTS", "STP", 4, false},
    {"STOP_SCRIPTS", "STP", 5, false},
    {"STOP_UI", "STP", 6, false},
    {"STOP_INPUT", "STP", 10, false},
    {"STOP_MOVE_INPUT", "STP", 11, false},
    {"STOP_ATTACK_INPUT", "STP", 12, false},
    {"STOP_CAMERA_INPUT", "STP", 14, false},
    {"STOP_ENEMY_ATTACKS", "STP", 19, false},
    // TODO(reversing): not confirmed yet. GAME = rules for the player.
    {"NO_LIGHT_ATTACK", "GAME", 8, false},
    {"NO_HEAVY_ATTACK", "GAME", 9, false},
    {"NO_JUMP", "GAME", 10, false},
    {"NO_POD_FIRE", "GAME", 11, false},
    {"NO_EVADE", "GAME", 14, false},
    {"NO_MOVE", "GAME", 15, false},
    {"HACKING", "GAME", 17, false},
    {"PLAYING_9S", "GAME", 18, false},
    {"PLAYING_A2", "GAME", 19, false},
    {"PLAYING_PASCAL", "GAME", 20, false},
};

// Speed categories (nier.game.set_category_speed). TODO(reversing): which objects follow each one is not confirmed; live,
// set_speed on category 0 (which the others inherit) moved the player and the enemies.
inline constexpr Named speed[] = {
    {"SCENE", 0},
    {"PLAYER", 1},
    {"ENEMY", 2},
    {"OTHER", 3},
};

// Name of `value` in a table (nullopt if unknown).
inline std::optional<std::string_view> name_of(std::span<const Named> table, int32_t value) {
    for (const auto& n : table) {
        if (n.value == value) {
            return n.name;
        }
    }
    return std::nullopt;
}
} // namespace nierfw::sdk::enums
