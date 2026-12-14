#include "StartMenuInterception.h"

#include "Logger.h"

#include <string>

namespace copysab {

namespace {

constexpr uint32_t kLeftWinVk = VK_LWIN;
constexpr uint32_t kRightWinVk = VK_RWIN;

// Marks key events injected by us so we can ignore them in the hook proc.
constexpr ULONG_PTR kInjectedExtraInfo = 0xC0AB5AB0;

bool IsWinKey(uint32_t vk) {
    return vk == kLeftWinVk || vk == kRightWinVk;
}

std::wstring VkToString(uint32_t vk) {
    if (vk == kLeftWinVk) {
        return L"LWIN";
    }
    if (vk == kRightWinVk) {
        return L"RWIN";
    }
    return std::to_wstring(vk);
}

} // namespace

StartMenuInterception* StartMenuInterception::s_instance = nullptr;

StartMenuInterception::StartMenuInterception() = default;

StartMenuInterception::~StartMenuInterception() {
    // The caller is expected to have stopped us explicitly. If not, we cannot
    // safely tear down the hook here because HookEngine is no longer available.
    if (m_active.load()) {
        Logger::Warn(L"StartMenuInterception destroyed while still active");
    }
}

bool StartMenuInterception::Start(HookEngine& /*engine*/,
                                  StartMenuToggleCallback callback,
                                  void* context) {
    if (m_active.exchange(true)) {
        Logger::Warn(L"StartMenuInterception::Start called while already active");
        return false;
    }

    if (callback == nullptr) {
        Logger::Error(L"StartMenuInterception::Start: callback is null");
        m_active.store(false);
        return false;
    }

    if (s_instance != nullptr) {
        Logger::Error(L"StartMenuInterception::Start: another instance is already registered");
        m_active.store(false);
        return false;
    }

    m_callback = callback;
    m_context = context;
    m_stopRequested.store(false);

    HANDLE readyEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (readyEvent == nullptr) {
        Logger::Error(L"StartMenuInterception::Start: failed to create ready event");
        m_active.store(false);
        return false;
    }

    s_instance = this;
    m_hookThread = std::thread(&StartMenuInterception::RunHookThread, this, readyEvent);

    // Capture the thread id as soon as the thread exists so Stop() can post
    // WM_QUIT to it even if the hook fails to install.
    m_hookThreadId = GetThreadId(m_hookThread.native_handle());

    const DWORD waitResult = WaitForSingleObject(readyEvent, 5000);
    CloseHandle(readyEvent);

    if (waitResult != WAIT_OBJECT_0) {
        Logger::Error(L"StartMenuInterception::Start: worker thread did not become ready");
        m_stopRequested.store(true);
        if (m_hookThreadId != 0) {
            PostThreadMessageW(m_hookThreadId, WM_QUIT, 0, 0);
        }
        if (m_hookThread.joinable()) {
            m_hookThread.join();
        }
        s_instance = nullptr;
        m_active.store(false);
        return false;
    }

    if (m_hHook.load() == nullptr) {
        Logger::Error(L"StartMenuInterception::Start: hook was not installed");
        m_stopRequested.store(true);
        PostThreadMessageW(m_hookThreadId, WM_QUIT, 0, 0);
        if (m_hookThread.joinable()) {
            m_hookThread.join();
        }
        s_instance = nullptr;
        m_active.store(false);
        return false;
    }

    // TODO: install Start button click hook in twinui.pcshell.dll once the
    // target symbol / vtable index has been verified on a live Windows 11
    // system. Use HookEngine + HookSpec style like the taskbar module.
    Logger::Info(L"StartMenuInterception started");
    return true;
}

void StartMenuInterception::Stop(HookEngine& /*engine*/) {
    if (!m_active.exchange(false)) {
        return;
    }

    m_stopRequested.store(true);

    if (m_hookThreadId != 0) {
        PostThreadMessageW(m_hookThreadId, WM_QUIT, 0, 0);
    }

    if (m_hookThread.joinable()) {
        m_hookThread.join();
    }

    m_hookThreadId = 0;
    m_hHook.store(nullptr);
    m_callback = nullptr;
    m_context = nullptr;
    s_instance = nullptr;

    Logger::Info(L"StartMenuInterception stopped");
}

bool StartMenuInterception::IsActive() const {
    return m_active.load();
}

void StartMenuInterception::RunHookThread(HANDLE readyEvent) {
    HMODULE module = GetModuleHandleW(nullptr);
    m_hHook.store(SetWindowsHookExW(WH_KEYBOARD_LL, &LowLevelKeyboardProc, module, 0));

    if (m_hHook.load() == nullptr) {
        Logger::Error(L"StartMenuInterception: SetWindowsHookExW failed: {}", GetLastError());
    }

    if (readyEvent != nullptr) {
        SetEvent(readyEvent);
    }

    MSG msg{};
    while (!m_stopRequested.load()) {
        const BOOL gotMessage = GetMessageW(&msg, nullptr, 0, 0);
        if (gotMessage == -1) {
            Logger::Error(L"StartMenuInterception: GetMessageW failed: {}", GetLastError());
            break;
        }
        if (gotMessage == 0 || msg.message == WM_QUIT) {
            break;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    const HHOOK hook = m_hHook.exchange(nullptr);
    if (hook != nullptr) {
        if (!UnhookWindowsHookEx(hook)) {
            Logger::Warn(L"StartMenuInterception: UnhookWindowsHookEx failed: {}", GetLastError());
        }
    }
}

LRESULT CALLBACK StartMenuInterception::LowLevelKeyboardProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode < 0 || s_instance == nullptr) {
        return CallNextHookEx(nullptr, nCode, wParam, lParam);
    }

    const auto* const kbd = reinterpret_cast<KBDLLHOOKSTRUCT*>(lParam);
    const bool keyDown = (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN);
    const bool keyUp = (wParam == WM_KEYUP || wParam == WM_SYSKEYUP);
    if (!keyDown && !keyUp) {
        return CallNextHookEx(nullptr, nCode, wParam, lParam);
    }

    const bool isAutoRepeat = keyDown && (GetAsyncKeyState(static_cast<int>(kbd->vkCode)) & 0x8000) != 0;
    const bool injected = kbd->dwExtraInfo == kInjectedExtraInfo
                          || (kbd->flags & LLKHF_INJECTED) != 0
                          || (kbd->flags & LLKHF_LOWER_IL_INJECTED) != 0;

    const bool swallow = s_instance->OnKeyboardEvent(kbd->vkCode, keyDown, isAutoRepeat, injected);
    if (swallow) {
        return 1;
    }

    return CallNextHookEx(nullptr, nCode, wParam, lParam);
}

bool StartMenuInterception::OnKeyboardEvent(DWORD vk, bool keyDown, bool isAutoRepeat, bool injected) {
    if (!IsWinKey(vk)) {
        if (keyDown) {
            const WinKeyResult result = m_stateMachine.OnOtherKeyDown(vk, isAutoRepeat);
            if (result.injectSuppressedWinDown) {
                InjectKeyDown(m_stateMachine.HeldWinVk());
            }
            // Non-Win keys are never swallowed.
        }
        return false;
    }

    // Keys injected by us are passed through to avoid feedback loops.
    if (injected) {
        return false;
    }

    if (keyDown) {
        const WinKeyResult result = m_stateMachine.OnWinKeyDown(vk, isAutoRepeat);
        if (result.action == WinKeyAction::ToggleMenu && m_callback != nullptr) {
            m_callback(m_context);
        }
        Logger::Info(L"StartMenuInterception: Win key {} down -> action={}",
                     VkToString(vk),
                     static_cast<int>(result.action));
        return result.action == WinKeyAction::Suppress || result.action == WinKeyAction::ToggleMenu;
    }

    const WinKeyResult result = m_stateMachine.OnWinKeyUp(vk);
    if (result.action == WinKeyAction::ToggleMenu && m_callback != nullptr) {
        m_callback(m_context);
    }
    Logger::Info(L"StartMenuInterception: Win key {} up -> action={}",
                 VkToString(vk),
                 static_cast<int>(result.action));
    return result.action == WinKeyAction::Suppress || result.action == WinKeyAction::ToggleMenu;
}

void StartMenuInterception::InjectKeyDown(uint32_t vk) {
    INPUT input{};
    input.type = INPUT_KEYBOARD;
    input.ki.wVk = static_cast<WORD>(vk);
    input.ki.dwFlags = 0;
    input.ki.dwExtraInfo = kInjectedExtraInfo;
    if (SendInput(1, &input, sizeof(input)) != 1) {
        Logger::Warn(L"StartMenuInterception: failed to inject Win key down: {}", GetLastError());
    }
}

} // namespace copysab
