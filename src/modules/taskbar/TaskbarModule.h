#pragma once

namespace copysab {

class HookEngine;
class SymbolResolver;

struct TaskbarSettings {
    bool combineButtons = true;
    bool showLabels = false;
    int taskbarPosition = 0; // 0 = bottom, 1 = top, 2 = left, 3 = right
    bool smallButtons = false;
    bool classicTray = false;
};

// Legacy no-arg entry point kept for backward compatibility with src/core/Loader.cpp.
void InitializeTaskbarModule();

// Full initialization used by tests and future loader integration.
bool InitializeTaskbarModule(HookEngine& engine, SymbolResolver& symbols, const TaskbarSettings& settings);

void ShutdownTaskbarModule(HookEngine& engine);
bool ApplyTaskbarSettings(const TaskbarSettings& settings);

} // namespace copysab
