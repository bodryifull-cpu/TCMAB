#include "ExplorerModule.h"

#include "ContextMenuHooks.h"
#include "RibbonHooks.h"

#include <Logger.h>

namespace copysab {

namespace {

ExplorerSettings g_settings;
HookEngine g_hookEngine;
SymbolResolver g_symbolResolver;
bool g_initialized = false;

bool InitializeSymbolResolver(SymbolResolver& resolver) {
    // TODO: resolve additional modules as needed (explorer.exe, twinui.dll, etc.).
    if (!resolver.InitializeForCurrentProcess(GetModuleHandleW(L"shell32.dll"))) {
        Logger::Warn(L"ExplorerModule: failed to initialize symbol resolver for shell32.dll");
    }
    if (!resolver.InitializeForCurrentProcess(GetModuleHandleW(L"explorerframe.dll"))) {
        Logger::Warn(L"ExplorerModule: failed to initialize symbol resolver for explorerframe.dll");
    }
    return true;
}

} // namespace

bool InitializeExplorerModule(HookEngine& hookEngine,
                              SymbolResolver& symbolResolver,
                              const ExplorerSettings& settings) {
    g_settings = settings;

    InitializeSymbolResolver(symbolResolver);

    if (settings.classicContextMenu) {
        bool restartRequired = false;
        if (!EnableClassicContextMenuViaRegistry(&restartRequired)) {
            Logger::Error(L"ExplorerModule: failed to enable classic context menu via registry");
            // Registry failure is not fatal for module initialization per ADR-002 fail-safe.
        } else {
            Logger::Info(L"ExplorerModule: classic context menu registry change applied; restart required = {}",
                         restartRequired);
        }

        // Optional hook path; failures are logged and ignored.
        if (!InstallClassicContextMenuHooks(hookEngine, symbolResolver)) {
            Logger::Warn(L"ExplorerModule: optional context-menu hook path not installed");
        }
    }

    if (settings.classicRibbon) {
        if (!InstallClassicRibbonHooks(hookEngine, symbolResolver)) {
            Logger::Warn(L"ExplorerModule: optional ribbon hook path not installed");
        }
    }

    if (settings.darkLegacyDialogs) {
        // TODO: implement dark mode for legacy dialogs once target APIs are identified.
        Logger::Warn(L"ExplorerModule: darkLegacyDialogs is a stub");
    }

    g_initialized = true;
    return true;
}

void ShutdownExplorerModule(HookEngine& hookEngine) {
    RemoveClassicContextMenuHooks(hookEngine);
    RemoveClassicRibbonHooks(hookEngine);
    hookEngine.RemoveAll();
    // Revert the registry-based classic context menu so the stock Windows 11
    // menu comes back after the module stops (restart required to take effect).
    DisableClassicContextMenuViaRegistry();
    g_initialized = false;
}

bool ApplyExplorerSettings(const ExplorerSettings& settings) {
    g_settings = settings;

    if (settings.classicContextMenu) {
        bool restartRequired = false;
        if (!EnableClassicContextMenuViaRegistry(&restartRequired)) {
            return false;
        }
        (void)restartRequired;
    } else {
        bool restartRequired = false;
        if (!DisableClassicContextMenuViaRegistry(&restartRequired)) {
            return false;
        }
        (void)restartRequired;
    }

    // TODO: apply ribbon and dialog settings dynamically once implemented.
    return true;
}

bool InitializeExplorerModule() {
    return InitializeExplorerModule(g_hookEngine, g_symbolResolver, ExplorerSettings{});
}

} // namespace copysab
