#include "TaskButtonHooks.h"

#include "TaskbarModule.h"
#include "TaskbarPatterns.h"
#include "Logger.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstring>

namespace copysab {

namespace {

using GroupButtons_t = int(*)(void* self, int shouldGroup);
using SetText_t = int(*)(void* self, const wchar_t* text);
using SetIconSize_t = int(*)(void* self, int size);

void* g_originalGroupButtons = nullptr;
void* g_originalSetText = nullptr;
void* g_originalSetIconSize = nullptr;

int Detour_GroupButtons(void* self, int shouldGroup) {
    const auto original = reinterpret_cast<GroupButtons_t>(g_originalGroupButtons);
    if (original == nullptr) {
        return 0;
    }
    // TODO: Safe value substitution for combineButtons requires a verified signature.
    // Until then, pass the call through unchanged to avoid destabilizing explorer.
    return original(self, shouldGroup);
}

int Detour_SetText(void* self, const wchar_t* text) {
    const auto original = reinterpret_cast<SetText_t>(g_originalSetText);
    if (original == nullptr) {
        return 0;
    }
    // TODO: Safe modification for showLabels requires a verified signature.
    return original(self, text);
}

int Detour_SetIconSize(void* self, int size) {
    const auto original = reinterpret_cast<SetIconSize_t>(g_originalSetIconSize);
    if (original == nullptr) {
        return 0;
    }
    // TODO: Safe modification for smallButtons requires a verified signature.
    return original(self, size);
}

std::wstring Widen(const char* s) {
    if (s == nullptr) {
        return L"<null>";
    }
    return std::wstring(s, s + std::strlen(s));
}

} // namespace

bool InstallTaskButtonHooks(HookEngine& engine,
                            SymbolResolverCache& resolverCache,
                            PatternScanner& scanner,
                            const TaskbarSettings& settings,
                            std::vector<void*>& installedHooks) {
    (void)settings;

    const HMODULE explorerModule = GetModuleHandle(nullptr);
    if (explorerModule == nullptr) {
        Logger::Error(L"InstallTaskButtonHooks: cannot resolve explorer.exe module handle");
        return false;
    }

    const HMODULE twinuiModule = GetModuleHandleW(L"twinui.pcshell.dll");

    static const char* const kGroupButtonsCandidates[] = {
        "CTaskListWnd::_GroupButtons",
        "CTaskBand::GroupButtons",
    };

    static const char* const kSetTextCandidates[] = {
        "CTaskBtnGroup::SetText",
        "CTaskListWnd::ButtonText",
    };

    static const char* const kSetIconSizeCandidates[] = {
        "CTaskListWnd::SetIconSize",
        "CTray::SetButtonWidth",
    };

    const HookSpec specs[] = {
        {
            "TaskListGroupButtons",
            explorerModule,
            L"explorer.exe",
            kGroupButtonsCandidates,
            patterns::kTaskListGroupButtons,
            Detour_GroupButtons,
            &g_originalGroupButtons,
        },
        {
            "TaskBtnGroupSetText",
            explorerModule,
            L"explorer.exe",
            kSetTextCandidates,
            patterns::kTaskBtnGroupSetText,
            Detour_SetText,
            &g_originalSetText,
        },
        {
            "TaskListSetIconSize",
            twinuiModule != nullptr ? twinuiModule : explorerModule,
            twinuiModule != nullptr ? L"twinui.pcshell.dll" : L"explorer.exe",
            kSetIconSizeCandidates,
            patterns::kTaskListSetIconSize,
            Detour_SetIconSize,
            &g_originalSetIconSize,
        },
    };

    bool anyFailed = false;
    for (const auto& spec : specs) {
        SymbolResolver* resolver = resolverCache.Get(spec.module);
        if (resolver == nullptr) {
            Logger::Warn(L"InstallTaskButtonHooks: skipping '{}', no symbol resolver for {}",
                         Widen(spec.name), spec.moduleName);
            anyFailed = true;
            continue;
        }

        void* target = nullptr;
        if (InstallHookSpec(engine, *resolver, scanner, spec, &target)) {
            installedHooks.push_back(target);
        } else {
            anyFailed = true;
        }
    }

    return !anyFailed;
}

void RemoveTaskButtonHooks(HookEngine& engine, std::vector<void*>& installedHooks) {
    for (void* target : installedHooks) {
        engine.Remove(target);
    }
    installedHooks.clear();

    g_originalGroupButtons = nullptr;
    g_originalSetText = nullptr;
    g_originalSetIconSize = nullptr;
}

} // namespace copysab
