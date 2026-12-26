// Header of a .mot animation file. The game keeps the file as it is in memory (the fields read live by sdk/Motion are at
// the same offsets), so a file from disk can be handed to it. Checked against the .mot files inside wp0040.dat: version
// 0x20120405, records right after the 0x2C-byte header, 12 bytes each.
#pragma once

#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <string>

namespace nierfw::sdk::mot {
inline constexpr size_t HEADER_SIZE = 0x2C;
inline constexpr size_t RECORD_SIZE = 12;
inline constexpr uint32_t VERSION = 0x20120405;

struct Info {
    std::string name; // "pl0000_0009"
    uint32_t frames{};
    uint32_t records{};
};

// nullopt (and *error) if the bytes are not a complete .mot file. TODO(reversing): the keyframe data each record points
// to is not checked.
inline std::optional<Info> parse(std::span<const uint8_t> bytes, std::string* error = nullptr) {
    const auto fail = [&](const char* why) -> std::optional<Info> {
        if (error != nullptr) {
            *error = why;
        }
        return std::nullopt;
    };
    const auto u32 = [&](size_t at) {
        uint32_t v{};
        std::memcpy(&v, bytes.data() + at, sizeof(v));
        return v;
    };
    if (bytes.size() < HEADER_SIZE || std::memcmp(bytes.data(), "mot", 4) != 0) {
        return fail("not a .mot file");
    }
    if (u32(4) != VERSION) {
        return fail("unknown .mot version");
    }
    uint16_t frames{};
    std::memcpy(&frames, bytes.data() + 0x0A, sizeof(frames));
    const uint64_t offset = u32(0x0C), count = u32(0x10);
    if (frames == 0 || offset < HEADER_SIZE || offset + count * RECORD_SIZE > bytes.size()) {
        return fail("damaged .mot file");
    }
    const auto* name = reinterpret_cast<const char*>(bytes.data() + 0x18);
    return Info{std::string{name, strnlen(name, HEADER_SIZE - 0x18)}, frames, static_cast<uint32_t>(count)};
}
} // namespace nierfw::sdk::mot
