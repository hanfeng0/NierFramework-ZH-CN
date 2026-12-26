#include <utility>

#include "GameModule.hpp"

namespace nierfw::core::game_module {
namespace {
std::optional<Host> g_host{}; // written once before the framework's threads start
}

void set_host(Host host) {
    g_host = std::move(host);
}

const Host* host() {
    return g_host ? &*g_host : nullptr;
}

HMODULE module() {
    return g_host && g_host->game_base != 0 ? reinterpret_cast<HMODULE>(g_host->game_base) : GetModuleHandleW(nullptr);
}

uintptr_t base() {
    return reinterpret_cast<uintptr_t>(module());
}
} // namespace nierfw::core::game_module
