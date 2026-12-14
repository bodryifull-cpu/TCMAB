#pragma once

#include <HookEngine.h>
#include <SymbolResolver.h>

namespace copysab {

struct ExplorerSettings {
    bool classicContextMenu = true;
    bool classicRibbon = false;
    bool darkLegacyDialogs = false;
};

bool InitializeExplorerModule(HookEngine& hookEngine,
                              SymbolResolver& symbolResolver,
                              const ExplorerSettings& settings);

void ShutdownExplorerModule(HookEngine& hookEngine);

bool ApplyExplorerSettings(const ExplorerSettings& settings);

bool InitializeExplorerModule();

} // namespace copysab
