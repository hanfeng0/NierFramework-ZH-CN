#include <cmath>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <tuple>

#include "core/MotionOverrides.hpp"
#include "core/Paths.hpp"

#include "EntityBindings.hpp"
#include "LuaUtil.hpp"
#include "MotionBindings.hpp"

namespace nierfw::lua {
namespace {
namespace mo = core::motion_override;

// Handle of an optional Entity argument (nil = every entity).
uint32_t entity_arg(const char* fn, const sol::object& entity) {
    if (!entity.valid() || entity.get_type() == sol::type::lua_nil) {
        return 0;
    }
    if (!entity.is<LuaEntity>()) {
        throw sol::error{std::format("{}: the entity must be an Entity or nil", fn)};
    }
    return entity.as<LuaEntity>().handle;
}

void check_name(const char* fn, const std::string& motion) {
    if (motion.empty() || motion.size() > 20 || motion.find('_') == std::string::npos) {
        throw sol::error{std::format("{}: the motion must be a full name, e.g. \"pl0000_0009\" (entity:get_motion().name)", fn)};
    }
}
} // namespace

uint32_t motion_number(const char* fn, const sol::object& motion) {
    if (motion.is<int64_t>() && motion.get_type() == sol::type::number) {
        const auto n = motion.as<int64_t>();
        if (n >= 0 && n <= 0xFFFF) {
            return static_cast<uint32_t>(n);
        }
    } else if (motion.get_type() == sol::type::string) {
        const auto text = motion.as<std::string>();
        if (!text.empty() && text.size() <= 4 && text.find_first_not_of("0123456789abcdefABCDEF") == std::string::npos) {
            return static_cast<uint32_t>(std::stoul(text, nullptr, 16));
        }
    }
    throw sol::error{std::format("{}: motion must be 1..4 hex digits (\"0100\") or a number 0..0xFFFF", fn)};
}

void bind_motion(sol::state& lua, sol::table nier) {
    auto motion = lua.create_table();
    nier["motion"] = motion;

    lua.new_usertype<mo::File>("MotionFile", sol::no_constructor, "name", sol::readonly(&mo::File::name), "frames",
        sol::readonly(&mo::File::frames), sol::meta_function::to_string,
        [](const mo::File& f) { return std::format("MotionFile({}, {} frames)", f.name, f.frames); });

    // nier.motion.load(path) -> MotionFile, or nil + error. Relative paths start at the nierframework folder.
    motion["load"] = [](const std::string& path) -> std::tuple<sol::optional<mo::File>, sol::optional<std::string>> {
        try {
            std::filesystem::path p{std::u8string{path.begin(), path.end()}};
            return {mo::load(p.is_absolute() ? p : paths::framework_dir() / p), sol::nullopt};
        } catch (const std::exception& e) {
            return {sol::nullopt, std::string{e.what()}};
        }
    };

    // nier.motion.replace("pl0000_0009", "0010" | MotionFile[, entity])
    motion["replace"] = [](const std::string& from, sol::object to, sol::object entity) {
        constexpr auto fn = "nier.motion.replace";
        check_name(fn, from);
        const auto handle = entity_arg(fn, entity);
        if (to.is<mo::File>()) {
            mo::set_file(from, handle, to.as<mo::File>());
        } else {
            mo::set_number(from, handle, motion_number(fn, to));
        }
    };

    // nier.motion.restore("pl0000_0009"[, entity]) -> true if there was a replacement
    motion["restore"] = [](const std::string& from, sol::object entity) {
        return mo::clear(from, entity_arg("nier.motion.restore", entity));
    };

    // { available, rules, replaced }
    motion["status"] = [](sol::this_state ts) {
        const auto s = mo::stats();
        return sol::state_view{ts}.create_table_with("available", s.available, "rules", s.rules, "replaced", s.replaced);
    };
}
} // namespace nierfw::lua
