#pragma once

#include "StartMenuInterceptionState.h"

#include "HookEngine.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <atomic>
#include <thread>

namespace copysab {

using StartMenuToggleCallback = void(*)(void* context);

// Intercepts the Windows 11 Start menu open gesture (Win key, Start button)
// and routes it to a caller-supplied callback. The actual menu window is
// implemented elsewhere; this class only provides the interception mechanism.
class StartMenuInterception {
public:
    StartMenuInterception();
    ~StartMenuInterception();

    StartMenuInterception(const StartMenuInterception&) = delete;
    StartMenuInterception& operator=(const StartMenuInterception&) = delete;

    // Installs the low-level keyboard hook and prepares the Start-button hook.
    // The keyboard hook runs on a dedicated worker thread with its own message
    // loop, because WH_KEYBOARD_LL requires one.
    bool Start(HookEngine& engine, StartMenuToggleCallback callback, void* context);

    // Removes all installed hooks and stops the worker thread.
    void Stop(HookEngine& engine);

    bool IsActive() const;

private:
    static LRESULT CALLBACK LowLevelKeyboardProc(int nCode, WPARAM wParam, LPARAM lParam);

    void RunHookThread(HANDLE readyEvent);

    // Returns true if the original key event should be swallowed.
    bool OnKeyboardEvent(DWORD vk, bool keyDown, bool isAutoRepeat, bool injected);
    void InjectKeyDown(uint32_t vk);

    std::atomic<bool> m_active{false};
    std::atomic<bool> m_stopRequested{false};
    std::thread m_hookThread;
    DWORD m_hookThreadId = 0;
    std::atomic<HHOOK> m_hHook{nullptr};

    StartMenuToggleCallback m_callback = nullptr;
    void* m_context = nullptr;

    WinKeyStateMachine m_stateMachine;

    // Keep the hook instance reachable from the static low-level callback.
    static StartMenuInterception* s_instance;
};

} // namespace copysab
