#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace nierfw::core::mod_settings {
// Options that mods declare once and every menu shows: our ImGui menu and, when the game is hosted by YoRHa Protocol,
// its Mod Menu. This layer knows nothing about Lua: menus read and change atomics on any thread, and whoever owns the
// card collects the changes later on its own thread (take_changes).
enum class Kind : uint32_t { Switch = 0, Button = 1, Stepper = 2, Slider = 3, Choice = 4 };

struct OptionDesc {
    Kind kind{};
    std::string key;  // unique in the card (buttons too)
    std::string name; // shown
    std::string info; // help text
    std::string unit; // shown after a number ("m", "%")
    float min{}, max{}, step{};       // Slider
    std::vector<float> steps;         // Stepper: the allowed values, ascending
    std::vector<std::string> choices; // Choice
    float initial{};                  // Switch 0/1, Choice 0-based index

    // Same option for a menu that already shows it (everything but the current value).
    bool same_layout(const OptionDesc& other) const;
};

struct Card;

struct Option {
    OptionDesc desc;
    Card* card{};
    size_t index{};
    std::atomic<float> current{};
};

// Cards are never freed (menus keep pointers to them); one whose script is gone is just not `active`.
struct Card {
    std::string owner; // script file
    std::string title; // unique
    std::string subtitle;
    std::vector<std::unique_ptr<Option>> options;
    std::atomic_bool active{false};
};

struct Change {
    Card* card{};
    size_t option{};
    float value{};
};

// Adds a card and hands it to the publisher. A card with the same title and the same options (script reload) is reused,
// so a menu that already shows it keeps working. Returns nullptr if another active card has the title.
Card* add(std::string owner, std::string title, std::string subtitle, std::vector<OptionDesc> options);
void deactivate_all();
std::vector<Card*> active_cards();

float value(const Option& o);
// From a menu: puts the value in range, stores it and queues the change. Ignored if the card isn't active.
void change(Option& o, float value);
// From the owner: stores without queueing.
void store(Option& o, float value);
// Nearest valid value for the option (0 for a non-finite one).
float sanitize(const OptionDesc& d, float value);
std::vector<Change> take_changes();

// Shows new cards in another menu (called once per new card, on the adding thread). Set before any card is added.
void set_publisher(std::function<void(Card&)> publisher);
} // namespace nierfw::core::mod_settings
