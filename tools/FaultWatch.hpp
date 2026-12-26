// Test helper: counts access violations the moment they are raised, even the ones an __except would handle. YoRHa
// Protocol watches the process the same way (vectored handler) and reports each of them as a crash of the mod, so
// probing bad memory with SEH / IsBadReadPtr is not harmless there.
#pragma once

#include <atomic>
#include <cstdio>
#include <cwchar>

#include <Windows.h>

namespace fault_watch {
inline std::atomic<unsigned> g_count{0};
inline const wchar_t* g_ignored_module{}; // file name of a module that crashes on purpose

inline LONG CALLBACK on_exception(EXCEPTION_POINTERS* info) {
    if (info->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION) {
        return EXCEPTION_CONTINUE_SEARCH;
    }
    const auto describe = [](const void* address, wchar_t (&name)[MAX_PATH]) {
        HMODULE module{};
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            static_cast<const wchar_t*>(address), &module);
        name[0] = L'\0';
        GetModuleFileNameW(module, name, MAX_PATH);
        const auto slash = std::wcsrchr(name, L'\\');
        std::wmemmove(name, slash != nullptr ? slash + 1 : name, std::wcslen(slash != nullptr ? slash + 1 : name) + 1);
        return static_cast<unsigned long long>(static_cast<const char*>(address) - reinterpret_cast<const char*>(module));
    };
    wchar_t name[MAX_PATH]{};
    describe(info->ExceptionRecord->ExceptionAddress, name);
    if (g_ignored_module != nullptr && _wcsicmp(name, g_ignored_module) == 0) {
        return EXCEPTION_CONTINUE_SEARCH;
    }
    if (g_count.fetch_add(1) < 3) { // the first ones are enough to find the code
        std::printf("ACCESS VIOLATION raised (address 0x%llX):\n", static_cast<unsigned long long>(info->ExceptionRecord->ExceptionInformation[1]));
        void* frames[24]{};
        const auto n = CaptureStackBackTrace(0, 24, frames, nullptr);
        for (USHORT i = 0; i < n; ++i) {
            const auto offset = describe(frames[i], name);
            std::printf("    %ls+0x%llX\n", name, offset);
        }
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

inline void start(const wchar_t* ignored_module = nullptr) {
    g_ignored_module = ignored_module;
    AddVectoredExceptionHandler(1, &on_exception);
}

// Prints the total; false if there was any.
inline bool ok() {
    if (const auto n = g_count.load(); n != 0) {
        std::printf("FAIL: %u access violations raised (YoRHa Protocol reports each one as a crash)\n", n);
        return false;
    }
    return true;
}
} // namespace fault_watch
