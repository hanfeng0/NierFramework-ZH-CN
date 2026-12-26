#pragma once

#include <cstdint>
#include <functional>

namespace nierfw::core::game_thread {
// Where EventBus::on_update comes from.
enum class TickSource {
    None,       // not determined yet / no reliable game thread found
    GameUpdate, // the GameUpdate anchor (mid hook) fires steadily on one thread
    Host,       // a mod loader hosts the game and GameUpdate doesn't qualify: the loader's own update callback
    Present,    // GameUpdate doesn't qualify, but entities spawn on the render thread -> render = game thread
};

const char* to_string(TickSource s);

struct Stats {
    uint64_t updates{}, presents{}, spawns{};
    double update_rate{}, present_rate{}; // calls per second (last measurement window)
    uint32_t update_tid{}, present_tid{}, spawn_tid{};
    bool update_tid_stable{true}; // GameUpdate always seen on the same thread
    TickSource source{TickSource::None};
    uint32_t game_tid{};
};

// Installs the GameUpdate mid hook and the EntitySpawn inline hook (anchors must be resolved).
void install_hooks();

// Called by the mod loader hosting the game (core::game_module::host) on its game logic task, before the update.
// Used as the tick only when the GameUpdate hook doesn't fire there.
void on_host_update();

// Called once per frame from the Present hook (render thread): rates, tick-source decision, Present ticks.
void on_present();

// True on the thread that runs game logic (as determined above). False while undetermined.
bool is_game_thread();

// Queues fn to run on the game thread at the start of the next game tick (before on_update
// subscribers). Thread-safe. Tasks are dropped (not run) if no tick source is ever found.
void run_on_game_thread(std::function<void()> fn);

Stats stats();
} // namespace nierfw::core::game_thread
