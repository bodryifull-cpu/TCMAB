#include "ExplorerModule.h"

#include "ContextMenuHooks.h"

#include <Logger.h>

namespace copysab {

namespace {

ExplorerSettings g_settings;
bool g_initialized = false;

} // namespace

bool InitializeExplorerModule(const ExplorerSettings& settings) {
    g_settings = settings;

    if (settings.classicContextMenu) {
        bool restartRequired = false;
        if (!EnableClassicContextMenuViaRegistry(&restartRequired)) {
            Logger::Error(L"ExplorerModule: failed to enable classic context menu via registry");
            // Registry failure is not fatal for module initialization per ADR-002 fail-safe.
        } else {
            Logger::Info(L"ExplorerModule: classic context menu registry change applied; restart required = {}",
                         restartRequired);
        }
    }

    g_initialized = true;
    return true;
}

void ShutdownExplorerModule() {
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

    return true;
}

} // namespace copysab
