#include "ContextMenuHooks.h"

#include <Logger.h>
#include <PatternScanner.h>

#include <string>

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace copysab {

namespace {

constexpr wchar_t kClassicContextMenuClsid[] =
    L"{86ca1aa0-34aa-4e8b-a509-50c905bae2a2}";
constexpr wchar_t kClsidRootPath[] =
    L"Software\\Classes\\CLSID\\{86ca1aa0-34aa-4e8b-a509-50c905bae2a2}";
constexpr wchar_t kInprocServer32Path[] =
    L"Software\\Classes\\CLSID\\{86ca1aa0-34aa-4e8b-a509-50c905bae2a2}\\InprocServer32";

// Symbols and patterns documented in docs/research/explorer-symbols.md.
// TODO: validate all signatures and patterns on a live Windows 11 system.
constexpr HookSpec kContextMenuSpecs[] = {
    {"?ContextMenu@CDefView@@QEAAJPEAUtagPOINT@@PEAPEAUHMENU__@@PAPAX@Z",
     "shell32.dll",
     "48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC ? 48 8B 01",
     "CDefView::ContextMenu"},
    {"?Execute@IExplorerCommand@@UEAAJPEAUIUnknown@@PEAUICOMInvokeCommandInfo@@@Z",
     "shell32.dll",
     "40 53 48 83 EC ? 48 8B 01 FF 15 ? ? ? ? 48 8B DA",
     "IExplorerCommand::Execute"},
};

// Detour stub for the context-menu hook path.
// TODO: replace with real implementation once target signatures are confirmed.
using ContextMenuThunk = void(*)();
ContextMenuThunk g_originalContextMenu = nullptr;

void Detour_ContextMenuStub() {
    // TODO: route to classic IContextMenu instead of modern menu.
    if (g_originalContextMenu) {
        g_originalContextMenu();
    }
}

void* ResolveHookTarget(SymbolResolver& resolver, const HookSpec& spec) {
    if (!spec.moduleName || spec.moduleName[0] == '\0') {
        return nullptr;
    }

    const std::wstring moduleWide(spec.moduleName, spec.moduleName + std::char_traits<char>::length(spec.moduleName));
    const HMODULE module = GetModuleHandleW(moduleWide.c_str());
    if (!module) {
        Logger::Warn(L"ContextMenuHooks: target module not loaded: {}", moduleWide);
        return nullptr;
    }

    if (spec.symbolName && spec.symbolName[0] != '\0') {
        const uintptr_t address = resolver.Resolve(spec.symbolName);
        if (address != 0) {
            Logger::Info(L"ContextMenuHooks: resolved {} via symbols", moduleWide);
            return reinterpret_cast<void*>(address);
        }
    }

    if (spec.idaPattern && spec.idaPattern[0] != '\0') {
        PatternScanner scanner;
        Pattern pattern;
        if (scanner.ParsePattern(spec.idaPattern, pattern)) {
            const uintptr_t address = scanner.FindPattern(module, pattern);
            if (address != 0) {
                Logger::Info(L"ContextMenuHooks: resolved {} via pattern", moduleWide);
                return reinterpret_cast<void*>(address);
            }
        }
    }

    return nullptr;
}

} // namespace

bool EnableClassicContextMenuViaRegistry(bool* restartRequired) {
    HKEY key = nullptr;
    LONG result = RegCreateKeyExW(
        HKEY_CURRENT_USER, kInprocServer32Path, 0, nullptr,
        REG_OPTION_NON_VOLATILE, KEY_WRITE, nullptr, &key, nullptr);
    if (result != ERROR_SUCCESS) {
        Logger::Error(L"EnableClassicContextMenuViaRegistry: RegCreateKeyExW failed: {}", result);
        return false;
    }

    // Set the (Default) value to an empty string, which is the documented trick.
    result = RegSetValueExW(key, nullptr, 0, REG_SZ,
                            reinterpret_cast<const BYTE*>(L""), sizeof(wchar_t));
    RegCloseKey(key);

    if (result != ERROR_SUCCESS) {
        Logger::Error(L"EnableClassicContextMenuViaRegistry: RegSetValueExW failed: {}", result);
        return false;
    }

    if (restartRequired) {
        *restartRequired = true;
    }
    return true;
}

bool DisableClassicContextMenuViaRegistry(bool* restartRequired) {
    const LONG result = RegDeleteTreeW(HKEY_CURRENT_USER, kClsidRootPath);
    if (result != ERROR_SUCCESS && result != ERROR_FILE_NOT_FOUND) {
        Logger::Error(L"DisableClassicContextMenuViaRegistry: RegDeleteTreeW failed: {}", result);
        return false;
    }

    if (restartRequired) {
        *restartRequired = true;
    }
    return true;
}

bool IsClassicContextMenuEnabled() {
    HKEY key = nullptr;
    const LONG result = RegOpenKeyExW(
        HKEY_CURRENT_USER, kInprocServer32Path, 0, KEY_READ, &key);
    if (result != ERROR_SUCCESS) {
        return false;
    }

    DWORD type = 0;
    wchar_t buffer[1] = {};
    DWORD size = sizeof(buffer);
    const LONG queryResult = RegQueryValueExW(
        key, nullptr, nullptr, &type,
        reinterpret_cast<BYTE*>(buffer), &size);
    RegCloseKey(key);

    if (queryResult != ERROR_SUCCESS && queryResult != ERROR_MORE_DATA) {
        return false;
    }

    return type == REG_SZ;
}

bool InstallClassicContextMenuHooks(HookEngine& hookEngine,
                                    SymbolResolver& symbolResolver) {
    // TODO: enable after confirming symbols and detour signatures on a live system.
    Logger::Warn(L"InstallClassicContextMenuHooks: hook path is a stub; not installing");

    for (const auto& spec : kContextMenuSpecs) {
        void* target = ResolveHookTarget(symbolResolver, spec);
        if (!target) {
            Logger::Warn(L"InstallClassicContextMenuHooks: failed to resolve {}",
                         std::wstring(spec.description, spec.description + std::char_traits<char>::length(spec.description)));
            continue;
        }

        // TODO: install real detour matching the target signature.
        (void)target;
        (void)hookEngine;
    }

    return false;
}

bool RemoveClassicContextMenuHooks(HookEngine& hookEngine) {
    if (g_originalContextMenu) {
        // TODO: remove the real detour once installed.
        (void)hookEngine;
        g_originalContextMenu = nullptr;
    }
    return true;
}

} // namespace copysab
