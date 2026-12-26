#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <spdlog/spdlog.h>

#include "core/ModSettings.hpp"

#include "Bindings.hpp"
#include "ConfigBindings.hpp"
#include "SettingsBindings.hpp"

namespace nierfw::lua {
namespace {
namespace ms = core::mod_settings;
using Clock = std::chrono::steady_clock;

constexpr auto SAVE_DELAY = std::chrono::milliseconds{500}; // dragging a slider must not write the file every frame

struct Entry {
    std::string script;
    sol::table values;
    sol::protected_function on_change;
    std::map<size_t, sol::protected_function> run; // buttons, by option index
    std::vector<float> seen;                       // last value of each option seen in `values`
    std::string save;                              // nier.config name, empty = not saved
    bool dirty{};
    Clock::time_point changed{};
};
// All Lua runs under one mutex: no locking here.
std::map<ms::Card*, Entry> g_entries{};

[[noreturn]] void fail(const std::string& what) {
    throw sol::error{"nier.settings.add: " + what};
}

std::string text_field(const sol::table& t, const char* key, bool required, const std::string& where) {
    const sol::object v = t[key];
    if (v.get_type() == sol::type::string) {
        return v.as<std::string>();
    }
    if (required || v.get_type() != sol::type::lua_nil) {
        fail(std::format("{}: `{}` must be a string", where, key));
    }
    return {};
}

float number_field(const sol::table& t, const char* key, const std::string& where) {
    const sol::object v = t[key];
    if (v.get_type() != sol::type::number || !std::isfinite(v.as<float>())) {
        fail(std::format("{}: `{}` must be a number", where, key));
    }
    return v.as<float>();
}

// Value of an option in the script's table -> number of the menus; nullopt if it has the wrong type.
std::optional<float> to_number(const ms::OptionDesc& d, const sol::object& v) {
    switch (d.kind) {
    case ms::Kind::Switch: return v.get_type() == sol::type::boolean ? std::optional{v.as<bool>() ? 1.0f : 0.0f} : std::nullopt;
    case ms::Kind::Slider:
    case ms::Kind::Stepper: return v.get_type() == sol::type::number ? std::optional{v.as<float>()} : std::nullopt;
    case ms::Kind::Choice:
        if (v.get_type() == sol::type::string) {
            const auto it = std::ranges::find(d.choices, v.as<std::string>());
            return it != d.choices.end() ? std::optional{static_cast<float>(it - d.choices.begin())} : std::nullopt;
        }
        return std::nullopt;
    case ms::Kind::Button: break;
    }
    return std::nullopt;
}

sol::object to_lua(sol::state_view lua, const ms::OptionDesc& d, float v) {
    switch (d.kind) {
    case ms::Kind::Switch: return sol::make_object(lua, v != 0.0f);
    case ms::Kind::Choice: return sol::make_object(lua, d.choices.at(static_cast<size_t>(v)));
    default:
        // float -> the short decimal the user sees (0.7, not 0.69999998807907)
        return sol::make_object(lua, std::round(static_cast<double>(v) * 1e4) / 1e4);
    }
}

ms::OptionDesc read_option(const sol::table& t, size_t number) {
    ms::OptionDesc d{};
    const auto where = std::format("option {}", number);
    const auto type = text_field(t, "type", true, where);
    d.name = text_field(t, "name", true, where);
    d.info = text_field(t, "info", false, where);
    d.unit = text_field(t, "unit", false, where);

    if (type == "button") {
        d.kind = ms::Kind::Button;
        d.key = std::format("button:{}", number);
        return d;
    }
    d.key = text_field(t, "key", true, where);
    if (type == "switch") {
        d.kind = ms::Kind::Switch;
    } else if (type == "slider") {
        d.kind = ms::Kind::Slider;
        d.min = number_field(t, "min", where);
        d.max = number_field(t, "max", where);
        const sol::object step = t["step"];
        d.step = step.get_type() == sol::type::lua_nil ? (d.max - d.min) / 100.0f : number_field(t, "step", where);
        if (!(d.min < d.max) || !(d.step > 0.0f)) {
            fail(where + ": a slider needs min < max and step > 0");
        }
    } else if (type == "stepper" || type == "choice") {
        const bool stepper = type == "stepper";
        d.kind = stepper ? ms::Kind::Stepper : ms::Kind::Choice;
        const char* field = stepper ? "steps" : "choices";
        const sol::object list = t[field];
        if (list.get_type() != sol::type::table) {
            fail(std::format("{}: `{}` must be a list", where, field));
        }
        const auto items = list.as<sol::table>();
        for (size_t i = 1; i <= items.size(); ++i) {
            const sol::object v = items[i];
            if (stepper && v.get_type() == sol::type::number && std::isfinite(v.as<float>())) {
                d.steps.push_back(v.as<float>());
            } else if (!stepper && v.get_type() == sol::type::string) {
                d.choices.push_back(v.as<std::string>());
            } else {
                fail(std::format("{}: `{}` must hold only {}", where, field, stepper ? "numbers" : "strings"));
            }
        }
        if (items.size() == 0) {
            fail(std::format("{}: `{}` is empty", where, field));
        }
        std::ranges::sort(d.steps);
    } else {
        fail(std::format("{}: unknown type '{}' (switch, slider, stepper, choice or button)", where, type));
    }
    return d;
}

void save(Entry& e) {
    e.dirty = false;
    if (e.save.empty()) {
        return;
    }
    if (const auto error = config_save(e.save, e.values)) {
        spdlog::warn("[Lua:{}] settings not saved: {}", e.script, *error);
    }
}
} // namespace

void bind_settings(sol::state& lua, sol::table nier) {
    auto settings = lua.create_table();
    nier["settings"] = settings;

    // nier.settings.add{ title, [subtitle], values, options, [save], [on_change] }. `values` is the script's own table
    // with the defaults: menus write into it and follow it when the script changes it. `save` = nier.config name: loaded
    // right here, saved after every change. on_change(key, value) runs on the game thread. See docs/lua-api.html.
    settings["add"] = [](sol::table t, sol::this_state ts) {
        const auto title = text_field(t, "title", true, "card");
        const auto subtitle = text_field(t, "subtitle", false, "card");
        const auto save_name = text_field(t, "save", false, "card");
        const sol::object values = t["values"], options = t["options"], on_change = t["on_change"];
        if (title.empty() || options.get_type() != sol::type::table) {
            fail("needs a `title` and an `options` list");
        }
        if (on_change.get_type() != sol::type::lua_nil && on_change.get_type() != sol::type::function) {
            fail("`on_change` must be a function");
        }

        Entry entry{};
        entry.script = current_script_name();
        entry.save = save_name;
        entry.values = values.get_type() == sol::type::table ? values.as<sol::table>() : sol::state_view{ts}.create_table();
        if (on_change.get_type() == sol::type::function) {
            entry.on_change = on_change.as<sol::protected_function>();
        }

        const auto list = options.as<sol::table>();
        std::vector<ms::OptionDesc> descs{};
        for (size_t i = 1; i <= list.size(); ++i) {
            const sol::object item = list[i];
            if (item.get_type() != sol::type::table) {
                fail(std::format("option {} must be a table", i));
            }
            const auto option = item.as<sol::table>();
            auto d = read_option(option, i);
            if (std::ranges::any_of(descs, [&](const auto& o) { return o.key == d.key; })) {
                fail(std::format("option {}: key '{}' is used twice", i, d.key));
            }
            if (d.kind == ms::Kind::Button) {
                const sol::object run = option["run"];
                if (run.get_type() != sol::type::function) {
                    fail(std::format("option {}: a button needs a `run` function", i));
                }
                entry.run[descs.size()] = run.as<sol::protected_function>();
            } else if (!to_number(d, entry.values[d.key])) {
                fail(std::format("option {}: `values.{}` must hold its default value ({})", i, d.key,
                    d.kind == ms::Kind::Switch ? "true / false" : (d.kind == ms::Kind::Choice ? "one of `choices`" : "a number")));
            }
            descs.push_back(std::move(d));
        }
        if (descs.empty()) {
            fail("`options` is empty");
        }

        if (!save_name.empty()) {
            // A hand-edited file may hold a choice that doesn't exist: keep the default then.
            std::vector<sol::object> defaults{};
            for (const auto& d : descs) {
                defaults.push_back(entry.values[d.key]);
            }
            config_load(save_name, entry.values, ts);
            for (size_t i = 0; i < descs.size(); ++i) {
                if (descs[i].kind != ms::Kind::Button && !to_number(descs[i], entry.values[descs[i].key])) {
                    entry.values[descs[i].key] = defaults[i];
                }
            }
        }
        for (auto& d : descs) {
            if (d.kind != ms::Kind::Button) {
                d.initial = *to_number(d, entry.values[d.key]);
            }
            entry.seen.push_back(d.initial);
        }

        auto* card = ms::add(entry.script, title, subtitle, std::move(descs));
        if (card == nullptr) {
            fail(std::format("another script already uses the title '{}'", title));
        }
        g_entries.insert_or_assign(card, std::move(entry));
    };
}

void tick_settings(sol::state& lua, const SettingsCall& call) {
    for (const auto& change : ms::take_changes()) {
        const auto it = g_entries.find(change.card);
        if (it == g_entries.end()) {
            continue;
        }
        auto& e = it->second;
        const auto& d = change.card->options[change.option]->desc;
        if (d.kind == ms::Kind::Button) {
            if (const auto run = e.run.find(change.option); run != e.run.end()) {
                call(e.script, run->second, sol::lua_nil, sol::lua_nil);
            }
            continue;
        }
        const auto v = to_lua(lua, d, change.value);
        e.values[d.key] = v;
        e.seen[change.option] = change.value;
        e.dirty = true;
        e.changed = Clock::now();
        if (e.on_change.valid() && !call(e.script, e.on_change, sol::make_object(lua, d.key), v)) {
            e.on_change = sol::protected_function{}; // reported once, like the other callbacks
        }
    }

    const auto now = Clock::now();
    for (auto& [card, e] : g_entries) {
        // A script may change its own table (hotkeys, profiles): the menus must show it.
        for (const auto& o : card->options) {
            if (o->desc.kind == ms::Kind::Button) {
                continue;
            }
            const auto v = to_number(o->desc, e.values[o->desc.key]);
            // Compared with what we saw last, not with the menu: a menu change may be on its way here.
            if (v && std::fabs(*v - e.seen[o->index]) > 1e-4f) {
                e.seen[o->index] = *v;
                ms::store(*o, *v);
                e.dirty = true;
                e.changed = now;
            }
        }
        if (e.dirty && now - e.changed >= SAVE_DELAY) {
            save(e);
        }
    }
}

void unload_settings() {
    for (auto& [card, e] : g_entries) {
        if (e.dirty) {
            save(e);
        }
    }
    g_entries.clear();
    ms::deactivate_all();
}
} // namespace nierfw::lua
