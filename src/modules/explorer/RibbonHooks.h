#pragma once

#include <ExplorerHookSpec.h>
#include <HookEngine.h>
#include <SymbolResolver.h>

namespace copysab {

// Infrastructure stub for the classic Explorer ribbon.
// TODO: validate ribbon symbols and detours on a live Windows 10/11 system.
bool InstallClassicRibbonHooks(HookEngine& hookEngine, SymbolResolver& symbolResolver);
bool RemoveClassicRibbonHooks(HookEngine& hookEngine);

} // namespace copysab
