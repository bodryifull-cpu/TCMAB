#include "TrayHooks.h"

#include "TaskbarModule.h"
#include "TaskbarPatterns.h"
#include "Logger.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstring>

namespace copysab {

namespace {

using TrayNotifyInit_t = int(*)(void* self, int arg);

void* g_originalTrayNotifyInit = nullptr;

int Detour_TrayNotifyInit(void* self, int arg) {
    const auto original = reinterpret_cast<TrayNotifyInit_t>(g_originalTrayNotifyInit);
    if (original == nullptr) {
        return 0;
    }
    // TODO: Safe modification for classicTray requires a verified signature.
    return original(self, arg);
}

std::wstring Widen(const char* s) {
    if (s == nullptr) {
        return L"<null>";
    }
    return std::wstring(s, s + std::strlen(s));
}

} // namespace

bool InstallTrayHooks(HookEngine& engine,
                      SymbolResolverCache& resolverCache,
                      PatternScanner& scanner,
                      const TaskbarSettings& settings,
                      std::vector<void*>& installedHooks) {
    (void)settings;

    const HMODULE explorerModule = GetModuleHandle(nullptr);
    if (explorerModule == nullptr) {
        Logger::Error(L"InstallTrayHooks: cannot resolve explorer.exe module handle");
        return false;
    }

    static const char* const kTrayNotifyCandidates[] = {
        "CTrayNotify::Init",
        "TrayClockButton",
        "CTrayClockWnd",
    };

    const HookSpec spec = {
        "TrayNotifyInit",
        explorerModule,
        L"explorer.exe",
        kTrayNotifyCandidates,
        patterns::kTrayNotifyInit,
        Detour_TrayNotifyInit,
        &g_originalTrayNotifyInit,
    };

    SymbolResolver* resolver = resolverCache.Get(explorerModule);
    if (resolver == nullptr) {
        Logger::Warn(L"InstallTrayHooks: skipping '{}', no symbol resolver for explorer.exe", Widen(spec.name));
        return false;
    }

    void* target = nullptr;
    if (InstallHookSpec(engine, *resolver, scanner, spec, &target)) {
        installedHooks.push_back(target);
        return true;
    }

    return false;
}

void RemoveTrayHooks(HookEngine& engine, std::vector<void*>& installedHooks) {
    for (void* target : installedHooks) {
        engine.Remove(target);
    }
    installedHooks.clear();
    g_originalTrayNotifyInit = nullptr;
}

} // namespace copysab
