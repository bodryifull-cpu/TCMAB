#include "TaskbarModule.h"

#include "TaskButtonHooks.h"
#include "TaskbarHookSpec.h"
#include "TaskbarMetrics.h"
#include "TrayHooks.h"
#include "Logger.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <vector>

namespace copysab {

namespace {

TaskbarSettings g_settings;
SymbolResolverCache g_resolverCache;
PatternScanner g_scanner;
std::vector<void*> g_taskButtonHooks;
std::vector<void*> g_trayHooks;

constexpr int kStuckRectsByteOffset = 12;
constexpr wchar_t kStuckRectsKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StuckRects3";
constexpr wchar_t kStuckRectsValue[] = L"Settings";

// Converts the UI position enum to the byte value stored in StuckRects3.
// TODO: verify on a live system. Research suggests:
//   StuckRects3 byte 12: 0 = left, 1 = top, 2 = right, 3 = bottom.
//   UI enum:             0 = bottom, 1 = top, 2 = left, 3 = right.
int UiPositionToStuckRects(int uiPosition) {
    switch (uiPosition) {
        case 0: return 3; // bottom
        case 1: return 1; // top
        case 2: return 0; // left
        case 3: return 2; // right
        default: return 3;
    }
}

} // namespace

void InitializeTaskbarModule() {
    static HookEngine engine;
    static SymbolResolver symbols;
    if (!InitializeTaskbarModule(engine, symbols, TaskbarSettings{})) {
        Logger::Warn(L"InitializeTaskbarModule() (no-arg overload) reported a partial or failed initialization");
    }
}

bool InitializeTaskbarModule(HookEngine& engine, SymbolResolver& symbols, const TaskbarSettings& settings) {
    g_settings = settings;

    const HMODULE explorerModule = GetModuleHandle(nullptr);
    if (explorerModule == nullptr) {
        Logger::Error(L"TaskbarModule: cannot obtain explorer.exe module handle");
        return false;
    }

    if (!symbols.InitializeForCurrentProcess(explorerModule)) {
        Logger::Warn(L"TaskbarModule: failed to initialize symbol resolver for explorer.exe; continuing with pattern fallback");
    }
    g_resolverCache.Register(explorerModule, symbols);

    bool ok = true;
    if (!InstallTaskButtonHooks(engine, g_resolverCache, g_scanner, settings, g_taskButtonHooks)) {
        ok = false;
    }
    if (!InstallTrayHooks(engine, g_resolverCache, g_scanner, settings, g_trayHooks)) {
        ok = false;
    }

    Logger::Info(L"TaskbarModule initialized ({} taskbar hooks, {} tray hooks)",
                 g_taskButtonHooks.size(), g_trayHooks.size());
    return ok;
}

void ShutdownTaskbarModule(HookEngine& engine) {
    RemoveTaskButtonHooks(engine, g_taskButtonHooks);
    RemoveTrayHooks(engine, g_trayHooks);
}

bool ApplyTaskbarPosition(int position) {
    const int stuckValue = UiPositionToStuckRects(position);

    HKEY key = nullptr;
    LSTATUS status = RegOpenKeyExW(HKEY_CURRENT_USER, kStuckRectsKey, 0, KEY_READ | KEY_WRITE, &key);
    if (status != ERROR_SUCCESS) {
        Logger::Error(L"ApplyTaskbarPosition: failed to open StuckRects3 key");
        return false;
    }

    DWORD type = 0;
    DWORD size = 0;
    status = RegQueryValueExW(key, kStuckRectsValue, nullptr, &type, nullptr, &size);
    if (status != ERROR_SUCCESS || type != REG_BINARY || size < static_cast<DWORD>(kStuckRectsByteOffset + 1)) {
        Logger::Error(L"ApplyTaskbarPosition: Settings value missing or too small");
        RegCloseKey(key);
        return false;
    }

    std::vector<uint8_t> buffer(size);
    status = RegQueryValueExW(key, kStuckRectsValue, nullptr, &type, buffer.data(), &size);
    if (status != ERROR_SUCCESS) {
        Logger::Error(L"ApplyTaskbarPosition: failed to read Settings value");
        RegCloseKey(key);
        return false;
    }

    buffer[kStuckRectsByteOffset] = static_cast<uint8_t>(stuckValue);

    status = RegSetValueExW(key, kStuckRectsValue, 0, REG_BINARY, buffer.data(), static_cast<DWORD>(buffer.size()));
    RegCloseKey(key);
    if (status != ERROR_SUCCESS) {
        Logger::Error(L"ApplyTaskbarPosition: failed to write Settings value");
        return false;
    }

    Logger::Info(L"ApplyTaskbarPosition: wrote StuckRects3 byte {} at offset {}", stuckValue, kStuckRectsByteOffset);
    // TODO: Explorer must be restarted for the change to take effect.
    // Optional automatic restart is not implemented yet to avoid unexpected shell disruption.
    return true;
}

bool ApplyTaskbarSettings(const TaskbarSettings& settings) {
    g_settings = settings;
    // TODO: Apply settings via installed hooks once detours are implemented and verified.
    // For now, only the stored configuration and the registry-based position are updated.
    return ApplyTaskbarPosition(settings.taskbarPosition);
}

} // namespace copysab
