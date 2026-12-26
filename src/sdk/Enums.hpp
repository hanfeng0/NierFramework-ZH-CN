#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

// Named game values exposed to mods (Lua nier.enums.*, nier.weapon.*, nier.quest.*; C API NIERFW_ACTION_* / NIERFW_LADDER_* / NIERFW_CAMERA_MODE_*).
// Values observed in game or read from the code that uses them (noted per entry). The exceptions are marked TODO(reversing)
// and, for flags, `confirmed = false`: test them before relying on them, then update the note. The C header repeats the numbers (not weapons / quests) and a unit test checks that both agree.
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

// Weapon item ids (nier.weapon.*; for nier.inventory.add, nier.player.set_weapon...). Constant = the game's English name.
// NierFramework reversing (build 0x6AC89519, 2026-12-26): ids of the game's WeaponInfoTable + its CORE_WP_NAME_* texts;
// 1001 (no weapon in hand) is only in the texts. 1000s small swords, 1200s large swords, 1400s spears, 1600s combat bracers.
inline constexpr Named weapon[] = {
    {"BARE_FISTS", 1001},
    {"FAITH", 1003},
    {"IRON_PIPE", 1013},
    {"BEASTBANE", 1020},
    {"ANCIENT_OVERLORD", 1030},
    {"PHOENIX_DAGGER", 1040},
    {"TYPE_4O_SWORD", 1050},
    {"TYPE_3_SWORD", 1060},
    {"VIRTUOUS_CONTRACT", 1070},
    {"CRUEL_OATH", 1071},
    {"YORHA_ISSUE_BLADE", 1080},
    {"MACHINE_SWORD", 1090},
    {"IRON_WILL", 1203},
    {"FANG_OF_THE_TWINS", 1213},
    {"BEASTLORD", 1220},
    {"PHOENIX_SWORD", 1230},
    {"TYPE_4O_BLADE", 1240},
    {"TYPE_3_BLADE", 1250},
    {"VIRTUOUS_TREATY", 1260},
    {"CRUEL_BLOOD_OATH", 1261},
    {"MACHINE_AXE", 1270},
    {"PHOENIX_LANCE", 1400},
    {"BEASTCURSE", 1420},
    {"DRAGOON_LANCE", 1430},
    {"SPEAR_OF_THE_USURPER", 1440},
    {"TYPE_4O_LANCE", 1450},
    {"TYPE_3_LANCE", 1460},
    {"VIRTUOUS_DIGNITY", 1470},
    {"CRUEL_ARROGANCE", 1471},
    {"MACHINE_SPEAR", 1480},
    {"TYPE_3_FISTS", 1600},
    {"TYPE_4O_FISTS", 1610},
    {"VIRTUOUS_GRIEF", 1620},
    {"CRUEL_LAMENT", 1621},
    {"DEMONS_CRY", 1630},
    {"ANGELS_FOLLY", 1640},
    {"MACHINE_HEADS", 1650},
    {"ENGINE_BLADE", 1875},
    {"CYPRESS_STICK", 1876},
    {"EMIL_HEADS", 1877},
};

// Side quest ids (nier.quest.*). Constant = the game's English name.
// NierFramework reversing (build 0x6AC89519, 2026-12-26): the quest table in the exe (+0xC4D820, 68 x 0x34 {id, "q120",
// ...}) + its PAUSE_QUEST_NAME_q%03d texts. Left out: 70, 131 and 470, which the table marks as unused (+0x30 = 1; the
// game's own lookups skip them), and named quests that are not in the table (360, 400, 401, 403, 920).
// 20 is "Sartre's Melancholy" in some regions; 410 is "11B's Memento" (a Lua name can't start with a digit).
inline constexpr Named quest[] = {
    {"JEAN_PAULS_MELANCHOLY", 20},
    {"MACHINE_EXAMINATION_1", 31},
    {"MACHINE_EXAMINATION_2", 32},
    {"FAMILY_SQUABBLE", 40},
    {"ANIMAL_CARE", 71},
    {"TURF_WAR", 72},
    {"MYSTERIOUS_LETTER", 85},
    {"UNDERGROUND_COLOSSEUM", 90},
    {"GAMBLERS_COLOSSEUM", 91},
    {"TRIAL_OF_SAND", 92},
    {"MYSTERIOUS_INVITATION", 95},
    {"ROBO_DOJO_WHITE_BELT", 100},
    {"ROBO_DOJO_BROWN_BELT", 101},
    {"ROBO_DOJO_BLACK_BELT", 102},
    {"ROBO_DOJO_RED_AND_WHITE_BELT", 103},
    {"ROBO_DOJO_RED_BELT", 104},
    {"LOST_GIRL", 110},
    {"THE_SUPPLY_TRADERS_REQUEST", 120},
    {"THE_MANAGERS_REQUEST", 121},
    {"CAMP_DEVELOPMENT", 122},
    {"ANEMONES_PAST", 123},
    {"AMNESIA", 130},
    {"RESISTANCE_DISAPPEARANCE", 140},
    {"JACKASS_RESEARCH", 150},
    {"IMPROVING_COMMUNICATIONS", 160},
    {"INVESTIGATING_COMMUNICATIONS", 162},
    {"TERMINAL_REPAIRS", 170},
    {"FIND_A_PRESENT", 171},
    {"DATA_ANALYSIS_FREAK", 180},
    {"DATA_ANALYSIS_FREAK_2", 181},
    {"LORD_OF_THE_VALLEY", 210},
    {"VANQUISH_THE_BAD_BOT", 220},
    {"PLAY_WITH_US", 221},
    {"STORAGE_ELEMENT", 222},
    {"HALF_WIT_INVENTOR", 240},
    {"IDIOT_SAVANT", 250},
    {"GAME_DEV_MACHINE_LV_1", 290},
    {"GAME_DEV_MACHINE_LV_2", 291},
    {"GAME_DEV_MACHINE_LV_3", 292},
    {"SPEED_STAR", 300},
    {"EMILS_MEMORIES", 330},
    {"PHOTOGRAPHS", 340},
    {"MEMENTO_OF_11B", 410},
    {"TREASURE_HUNT_AT_THE_CASTLE", 440},
    {"THE_WANDERING_COUPLE", 500},
    {"DATA_ON_THE_OLD_WORLD", 520},
    {"CULINARY_RESEARCHER", 532},
    {"YORHA_BETRAYERS", 540},
    {"RECONNAISSANCE_SQUAD", 550},
    {"DEVOLAS_REQUEST", 560},
    {"POPOLAS_ERRAND", 561},
    {"THE_TWINS_REQUEST", 562},
    {"HERITAGE_OF_THE_PAST", 590},
    {"RETRIEVE_THE_CONFIDENTIAL_INTEL", 640},
    {"SORTING_TROUBLE", 650},
    {"SORTING_TROUBLE_2", 651},
    {"SORTING_TROUBLE_3", 652},
    {"STAMP_COLLECTING", 660},
    {"PARADE_ESCORT", 680},
    {"GATHERING_KEEPSAKES", 720},
    {"THE_WEAPON_DEALERS_REQUEST", 770},
    {"THE_RECLUSE", 800},
    {"THE_RECLUSE_STAYS_HOME", 801},
    {"THE_PERMANENT_RECLUSE", 802},
    {"EMILS_DETERMINATION", 900},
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
