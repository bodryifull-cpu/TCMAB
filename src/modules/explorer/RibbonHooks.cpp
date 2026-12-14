#include "RibbonHooks.h"

#include <Logger.h>

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace copysab {

namespace {

// Detour stub for the ribbon hook path.
// TODO: replace with real implementation once target signatures are confirmed.
using RibbonThunk = void(*)();
RibbonThunk g_originalRibbonInit = nullptr;

void Detour_RibbonInitStub() {
    // TODO: force classic ribbon initialization.
    if (g_originalRibbonInit) {
        g_originalRibbonInit();
    }
}

} // namespace

bool InstallClassicRibbonHooks(HookEngine& hookEngine,
                               SymbolResolver& symbolResolver) {
    // TODO: enable after confirming symbols and detour signatures on a live system.
    // Ribbon specs are defined in ExplorerHookSpec.h once validated.
    Logger::Warn(L"InstallClassicRibbonHooks: stub; not installing");
    (void)hookEngine;
    (void)symbolResolver;
    (void)&Detour_RibbonInitStub;
    return false;
}

bool RemoveClassicRibbonHooks(HookEngine& hookEngine) {
    // TODO: remove real detours once installed.
    (void)hookEngine;
    g_originalRibbonInit = nullptr;
    return true;
}

} // namespace copysab
