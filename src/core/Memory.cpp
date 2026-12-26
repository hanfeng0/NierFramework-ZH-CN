#include <cstring>

#include <Windows.h>

#include "Memory.hpp"

namespace nierfw::mem {
// The kernel does the copy and reports bad memory as an error. Touching it here under SEH would raise an exception first,
// and a host that watches the process (YoRHa Protocol) reports every access violation as a crash, handled or not.
bool safe_copy(void* dst, const void* src, size_t size) noexcept {
    return ReadProcessMemory(GetCurrentProcess(), src, dst, size, nullptr) != FALSE;
}

std::optional<SectionInfo> section_of(uintptr_t module_base, uintptr_t address) {
    const auto dos = safe_read<IMAGE_DOS_HEADER>(module_base);
    if (!dos || dos->e_magic != IMAGE_DOS_SIGNATURE) {
        return std::nullopt;
    }

    const auto nt_addr = module_base + dos->e_lfanew;
    const auto nt = safe_read<IMAGE_NT_HEADERS64>(nt_addr);
    if (!nt || nt->Signature != IMAGE_NT_SIGNATURE) {
        return std::nullopt;
    }

    const auto first_section = nt_addr + offsetof(IMAGE_NT_HEADERS64, OptionalHeader) + nt->FileHeader.SizeOfOptionalHeader;

    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
        const auto sec = safe_read<IMAGE_SECTION_HEADER>(first_section + i * sizeof(IMAGE_SECTION_HEADER));
        if (!sec) {
            return std::nullopt;
        }

        const auto start = module_base + sec->VirtualAddress;
        const auto size = sec->Misc.VirtualSize != 0 ? sec->Misc.VirtualSize : sec->SizeOfRawData;

        if (address >= start && address < start + size) {
            char name[IMAGE_SIZEOF_SHORT_NAME + 1]{};
            std::memcpy(name, sec->Name, IMAGE_SIZEOF_SHORT_NAME);

            return SectionInfo{
                .name = name,
                .executable = (sec->Characteristics & IMAGE_SCN_MEM_EXECUTE) != 0,
                .writable = (sec->Characteristics & IMAGE_SCN_MEM_WRITE) != 0,
            };
        }
    }

    return std::nullopt;
}
} // namespace nierfw::mem
