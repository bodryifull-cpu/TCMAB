#pragma once

#include <ExplorerHookSpec.h>
#include <HookEngine.h>
#include <SymbolResolver.h>

namespace copysab {

// Registry-based mechanism (primary, reliable on Windows 11).
// Creates HKCU\Software\Classes\CLSID\{86ca1aa0-34aa-4e8b-a509-50c905bae2a2}\InprocServer32
// with an empty default value. Explorer restart is required for the change to take effect.
bool EnableClassicContextMenuViaRegistry(bool* restartRequired = nullptr);
bool DisableClassicContextMenuViaRegistry(bool* restartRequired = nullptr);
bool IsClassicContextMenuEnabled();

// Hook-based mechanism (optional, no restart). Symbols + pattern fallback per ADR-002.
// TODO: signatures and detours must be validated on a live Windows 11 system.
bool InstallClassicContextMenuHooks(HookEngine& hookEngine, SymbolResolver& symbolResolver);
bool RemoveClassicContextMenuHooks(HookEngine& hookEngine);

} // namespace copysab
