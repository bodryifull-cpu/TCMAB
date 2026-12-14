#include "StartMenuInterceptionState.h"

namespace copysab {

WinKeyResult WinKeyStateMachine::OnWinKeyDown(uint32_t vk, bool isAutoRepeat) {
    WinKeyResult result;
    switch (m_state) {
        case State::Waiting:
            m_state = State::Pressed;
            m_heldWinVk = vk;
            result.action = WinKeyAction::Suppress;
            break;
        case State::Pressed:
            if (m_heldWinVk == vk && isAutoRepeat) {
                result.action = WinKeyAction::Suppress;
            } else {
                // A second Win key (or non-repeat Win down) while one is held
                // means the Win key is being used as a modifier.
                result.action = WinKeyAction::PassThrough;
                result.injectSuppressedWinDown = true;
                m_state = State::UsedAsModifier;
            }
            break;
        case State::UsedAsModifier:
            result.action = WinKeyAction::PassThrough;
            break;
    }
    return result;
}

WinKeyResult WinKeyStateMachine::OnOtherKeyDown([[maybe_unused]] uint32_t vk, [[maybe_unused]] bool isAutoRepeat) {
    WinKeyResult result;
    switch (m_state) {
        case State::Waiting:
            result.action = WinKeyAction::PassThrough;
            break;
        case State::Pressed:
            // Another key appeared while Win was held alone. The previously
            // suppressed Win down must be injected so the combination works.
            result.action = WinKeyAction::PassThrough;
            result.injectSuppressedWinDown = true;
            m_state = State::UsedAsModifier;
            break;
        case State::UsedAsModifier:
            result.action = WinKeyAction::PassThrough;
            break;
    }
    return result;
}

WinKeyResult WinKeyStateMachine::OnWinKeyUp(uint32_t vk) {
    WinKeyResult result;
    switch (m_state) {
        case State::Waiting:
            result.action = WinKeyAction::PassThrough;
            break;
        case State::Pressed:
            if (m_heldWinVk == vk) {
                result.action = WinKeyAction::ToggleMenu;
                m_state = State::Waiting;
                m_heldWinVk = 0;
            } else {
                // A different Win key was released; keep tracking ours.
                result.action = WinKeyAction::PassThrough;
            }
            break;
        case State::UsedAsModifier:
            if (m_heldWinVk == vk) {
                m_state = State::Waiting;
                m_heldWinVk = 0;
            }
            result.action = WinKeyAction::PassThrough;
            break;
    }
    return result;
}

bool WinKeyStateMachine::IsWinHeld() const {
    return m_state != State::Waiting;
}

uint32_t WinKeyStateMachine::HeldWinVk() const {
    return m_heldWinVk;
}

} // namespace copysab
