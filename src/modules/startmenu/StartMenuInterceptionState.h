#pragma once

#include <cstdint>

namespace copysab {

// Action produced by the Win-key state machine for a single input event.
enum class WinKeyAction {
    PassThrough,   // Let the key reach the next hook/application normally.
    Suppress,      // Swallow the key so the default handler never sees it.
    ToggleMenu,    // Swallow the key and request that our start menu toggle.
};

// Extra side-effect signaled alongside an action.
struct WinKeyResult {
    WinKeyAction action = WinKeyAction::PassThrough;

    // True when a previously-suppressed Win key down should be injected
    // before the current key is passed through. This happens when the user
    // presses Win alone and then presses another key while still holding Win
    // (e.g. Win+E). The initial Win down was suppressed to block the Start
    // menu, but now it must act as a modifier for the second key.
    bool injectSuppressedWinDown = false;
};

// Finite-state machine that tracks whether the Windows key is being used as a
// lone Start toggle or as a modifier. It is intentionally free of Windows API
// calls so it can be unit-tested without installing a low-level hook.
class WinKeyStateMachine {
public:
    WinKeyStateMachine() = default;

    // Feed keyboard events into the machine. |vk| is a virtual-key code.
    // |isAutoRepeat| is true for repeated KeyDown events while the key is held.
    WinKeyResult OnWinKeyDown(uint32_t vk, bool isAutoRepeat);
    WinKeyResult OnOtherKeyDown(uint32_t vk, bool isAutoRepeat);
    WinKeyResult OnWinKeyUp(uint32_t vk);

    bool IsWinHeld() const;
    uint32_t HeldWinVk() const;

private:
    enum class State {
        Waiting,          // No Win key is currently tracked.
        Pressed,          // Win is held alone; Start menu is suppressed.
        UsedAsModifier,   // Win was used as a modifier for another key.
    };

    State m_state = State::Waiting;
    uint32_t m_heldWinVk = 0; // Virtual-key code of the tracked Win key.
};

} // namespace copysab
