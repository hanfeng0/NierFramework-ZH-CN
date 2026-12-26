#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace nierfw::mem {
// Copies memory. Returns false if any byte of `src` is unreadable or of `dst` not writable, without raising an exception.
// A system call (~0.2 us): copy arrays in one go, not element by element.
bool safe_copy(void* dst, const void* src, size_t size) noexcept;

// Reads a T from a game address; nullopt if the address is null or unreadable.
template <typename T> std::optional<T> safe_read(uintptr_t address) noexcept {
    T value{};
    if (address == 0 || !safe_copy(&value, reinterpret_cast<const void*>(address), sizeof(T))) {
        return std::nullopt;
    }
    return value;
}

// Writes a T to a game address; false if the address is null or not writable.
template <typename T> bool safe_write(uintptr_t address, const T& value) noexcept {
    return address != 0 && safe_copy(reinterpret_cast<void*>(address), &value, sizeof(T));
}

// Text at `address` up to its terminator, read in blocks. nullopt if unreadable or longer than `max` characters.
template <typename Char> std::optional<std::basic_string<Char>> safe_string(uintptr_t address, size_t max) {
    std::basic_string<Char> out{};
    while (address != 0 && out.size() < max) {
        constexpr size_t BLOCK = 64; // aligned, so a block never reaches into a page the text doesn't use
        Char block[BLOCK / sizeof(Char)];
        const size_t count = std::min((BLOCK - address % BLOCK) / sizeof(Char), max - out.size());
        if (count == 0 || !safe_copy(block, reinterpret_cast<const void*>(address), count * sizeof(Char))) {
            return std::nullopt;
        }
        for (size_t i = 0; i < count; ++i) {
            if (block[i] == Char{}) {
                return out;
            }
            out.push_back(block[i]);
        }
        address += count * sizeof(Char);
    }
    return std::nullopt;
}

// PE section info for an address inside a loaded module.
struct SectionInfo {
    std::string name;
    bool executable{};
    bool writable{};
};
std::optional<SectionInfo> section_of(uintptr_t module_base, uintptr_t address);
} // namespace nierfw::mem
