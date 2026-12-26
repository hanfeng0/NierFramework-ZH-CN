#include <algorithm>
#include <cmath>
#include <mutex>
#include <utility>

#include "ModSettings.hpp"

namespace nierfw::core::mod_settings {
namespace {
std::mutex g_mutex{}; // guards the containers below, never held while calling out
std::vector<std::unique_ptr<Card>> g_cards{};
std::vector<Change> g_changes{};
std::function<void(Card&)> g_publisher{};
constexpr size_t MAX_CHANGES = 1024;

bool same_layout(const Card& card, const std::vector<OptionDesc>& options) {
    return std::ranges::equal(card.options, options, [](const auto& a, const auto& b) { return a->desc.same_layout(b); });
}
} // namespace

bool OptionDesc::same_layout(const OptionDesc& o) const {
    return kind == o.kind && key == o.key && name == o.name && info == o.info && unit == o.unit && min == o.min && max == o.max &&
           step == o.step && steps == o.steps && choices == o.choices;
}

float sanitize(const OptionDesc& d, float v) {
    if (!std::isfinite(v)) {
        v = 0.0f;
    }
    switch (d.kind) {
    case Kind::Switch:
    case Kind::Button: return v != 0.0f ? 1.0f : 0.0f;
    case Kind::Slider: return std::clamp(v, d.min, d.max);
    case Kind::Choice:
        return d.choices.empty() ? 0.0f : std::clamp(std::round(v), 0.0f, static_cast<float>(d.choices.size() - 1));
    case Kind::Stepper:
        return d.steps.empty() ? v : *std::ranges::min_element(d.steps, {}, [v](float s) { return std::fabs(s - v); });
    }
    return v;
}

Card* add(std::string owner, std::string title, std::string subtitle, std::vector<OptionDesc> options) {
    Card* card{};
    bool is_new = false;
    std::function<void(Card&)> publisher{};
    {
        std::scoped_lock _{g_mutex};
        for (const auto& c : g_cards) {
            if (c->title != title) {
                continue;
            }
            if (c->active) {
                return nullptr;
            }
            if (c->subtitle == subtitle && same_layout(*c, options)) {
                card = c.get();
            }
        }
        if (card == nullptr) {
            is_new = true;
            auto c = std::make_unique<Card>();
            c->title = std::move(title);
            c->subtitle = std::move(subtitle);
            for (auto& d : options) {
                auto o = std::make_unique<Option>();
                o->desc = d;
                o->card = c.get();
                o->index = c->options.size();
                c->options.push_back(std::move(o));
            }
            card = c.get();
            g_cards.push_back(std::move(c));
        }
        card->owner = std::move(owner);
        for (size_t i = 0; i < options.size(); ++i) {
            store(*card->options[i], options[i].initial);
        }
        card->active = true;
        publisher = g_publisher;
    }
    if (is_new && publisher) {
        publisher(*card);
    }
    return card;
}

void deactivate_all() {
    std::scoped_lock _{g_mutex};
    for (const auto& c : g_cards) {
        c->active = false;
    }
    g_changes.clear();
}

std::vector<Card*> active_cards() {
    std::scoped_lock _{g_mutex};
    std::vector<Card*> out{};
    for (const auto& c : g_cards) {
        if (c->active) {
            out.push_back(c.get());
        }
    }
    return out;
}

float value(const Option& o) {
    return o.current.load(std::memory_order_relaxed);
}

void store(Option& o, float v) {
    o.current.store(sanitize(o.desc, v), std::memory_order_relaxed);
}

void change(Option& o, float v) {
    v = sanitize(o.desc, v);
    std::scoped_lock _{g_mutex};
    if (!o.card->active) {
        return;
    }
    const bool button = o.desc.kind == Kind::Button;
    if (!button) {
        if (o.current.exchange(v, std::memory_order_relaxed) == v) {
            return;
        }
        // Dragging a slider changes it every frame: only the last value of an option matters.
        for (auto& c : g_changes) {
            if (c.card == o.card && c.option == o.index) {
                c.value = v;
                return;
            }
        }
    }
    if (g_changes.size() < MAX_CHANGES) {
        g_changes.push_back(Change{o.card, o.index, v});
    }
}

std::vector<Change> take_changes() {
    std::scoped_lock _{g_mutex};
    return std::exchange(g_changes, {});
}

void set_publisher(std::function<void(Card&)> publisher) {
    std::scoped_lock _{g_mutex};
    g_publisher = std::move(publisher);
}
} // namespace nierfw::core::mod_settings
