#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace nierfw::core::motion_override {
// Animation replacement: when the game looks up a motion by number (MotionFind anchor, used by the play-motion function
// and most behaviors), a rule can answer with another motion of the same character or with a .mot file from disk.
// Rules apply the next time the game starts that motion, not to the one already playing. Any thread.
// TODO(reversing): validate live (motions the game reaches without MotionFind are not replaced).

struct File {
    uintptr_t data{}; // the file in memory, kept for the life of the process (the game may still be playing it)
    std::string name;
    uint32_t frames{};
};

// Reads and checks a .mot file; the same unchanged file is only loaded once. Throws std::runtime_error on failure.
File load(const std::filesystem::path& path);

// `motion` = full name as entity:get_motion() reports it ("pl0000_0009"). entity 0 = every entity; a rule for one
// entity goes before the general one.
void set_number(const std::string& motion, uint32_t entity, uint32_t number);
void set_file(const std::string& motion, uint32_t entity, const File& file);
bool clear(const std::string& motion, uint32_t entity);
void clear_all();

struct Stats {
    bool available{};
    size_t rules{};
    uint64_t replaced{}; // lookups answered by a rule
};
Stats stats();

void install_hooks();
} // namespace nierfw::core::motion_override
