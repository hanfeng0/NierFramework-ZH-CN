// NierFramework - DLL entry point.
// Loaded as the dinput8.dll proxy, DllMain applies what must happen before the game starts (memory pools) and spawns the
// init thread; nothing heavy runs under the loader lock. Loaded under any other file name (a YoRHa Protocol mod), it waits
// for the host to call the exported entry point (YorhaHost.cpp).

#include <atomic>
#include <format>
#include <string>

#include <Windows.h>

#include "core/Addresses.hpp"
#include "core/Config.hpp"
#include "core/Framework.hpp"
#include "core/MemoryPools.hpp"

#include "Startup.hpp"

namespace nierfw::loader {
namespace {
std::atomic_bool g_started{false};

DWORD WINAPI startup_thread(LPVOID param) {
    g_framework = new Framework{static_cast<HMODULE>(param)};
    g_framework->late_init();
    return 0;
}

// Two copies in one process (dinput8.dll and the mod) would hook everything twice: the first one wins.
bool claim_process() {
    const auto name = std::format(L"Local\\NierFramework-{}", GetCurrentProcessId());
    const auto mutex = CreateMutexW(nullptr, FALSE, name.c_str()); // kept open for the life of the process
    if (mutex != nullptr && GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(mutex);
        return false;
    }
    return true;
}
} // namespace

bool start_framework(HMODULE self) {
    if (g_started || !claim_process()) {
        return false;
    }
    g_started = true;

    // Before any game code runs: what must change before the game starts. Light work only: config, anchor registration
    // and the memory pool sizes.
    config::load();
    addresses::register_all(core::AnchorResolver::get());
    core::memory_pools::apply_at_startup();

    if (const auto thread = CreateThread(nullptr, 0, startup_thread, self, 0, nullptr); thread != nullptr) {
        CloseHandle(thread);
    }
    return true;
}

bool started() {
    return g_started;
}
} // namespace nierfw::loader

namespace {
bool is_proxy(HMODULE module) {
    wchar_t path[MAX_PATH * 2]{};
    const auto len = GetModuleFileNameW(module, path, static_cast<DWORD>(std::size(path)));
    const std::wstring file{path, len};
    return _wcsicmp(file.substr(file.find_last_of(L"\\/") + 1).c_str(), L"dinput8.dll") == 0;
}
} // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        if (is_proxy(module)) {
            nierfw::loader::start_framework(module);
        }
    }

    return TRUE;
}
