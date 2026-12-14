#pragma once

namespace copysab {

class HookEngine;
class SymbolResolver;

struct StartMenuSettings {
    bool enabled = true;
    int maxRecentItems = 10;
    bool interceptWinKey = true;
};

// Creates the start menu window and (when requested) the Win-key interception
// mechanism. Returns false only when the menu window cannot be started; an
// interception failure is logged as a warning and does not block the module.
bool InitializeStartMenuModule(HookEngine& engine,
                               SymbolResolver& symbols,
                               const StartMenuSettings& settings);

// Stops the module and removes all hooks. Idempotent.
void ShutdownStartMenuModule(HookEngine& engine);

// Applies new settings on the fly. Safe to call from any thread, including the
// IPC thread. Returns true when the resulting state matches the request.
// The overload that takes a HookEngine is preferred when the engine is known;
// the no-engine overload reuses the engine supplied to the last Initialize call.
bool ApplyStartMenuSettings(HookEngine& engine, const StartMenuSettings& settings);
bool ApplyStartMenuSettings(const StartMenuSettings& settings);

// Returns true when the module is currently initialized (window is running).
bool IsStartMenuModuleActive();

// Test helper: when enabled, the module creates a no-op window instead of a
// real HWND and never installs low-level keyboard hooks. This keeps the unit
// tests headless and avoids interfering with the host shell.
void SetStartMenuModuleHeadlessForTests(bool headless);

} // namespace copysab
