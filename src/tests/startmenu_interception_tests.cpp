#include <gtest/gtest.h>

#include "StartMenuInterceptionState.h"

namespace copysab {

namespace {

constexpr uint32_t kLWin = 0x5B; // VK_LWIN
constexpr uint32_t kRWin = 0x5C; // VK_RWIN
constexpr uint32_t kEKey = 'E';
constexpr uint32_t kRKey = 'R';

} // namespace

TEST(WinKeyStateMachine, SingleWinKeyTogglesMenu) {
    WinKeyStateMachine sm;

    const WinKeyResult down = sm.OnWinKeyDown(kLWin, false);
    EXPECT_EQ(down.action, WinKeyAction::Suppress);
    EXPECT_FALSE(down.injectSuppressedWinDown);
    EXPECT_TRUE(sm.IsWinHeld());
    EXPECT_EQ(sm.HeldWinVk(), kLWin);

    const WinKeyResult up = sm.OnWinKeyUp(kLWin);
    EXPECT_EQ(up.action, WinKeyAction::ToggleMenu);
    EXPECT_FALSE(up.injectSuppressedWinDown);
    EXPECT_FALSE(sm.IsWinHeld());
}

TEST(WinKeyStateMachine, WinEIsModifier) {
    WinKeyStateMachine sm;

    EXPECT_EQ(sm.OnWinKeyDown(kLWin, false).action, WinKeyAction::Suppress);

    const WinKeyResult eDown = sm.OnOtherKeyDown(kEKey, false);
    EXPECT_EQ(eDown.action, WinKeyAction::PassThrough);
    EXPECT_TRUE(eDown.injectSuppressedWinDown);
    EXPECT_EQ(sm.HeldWinVk(), kLWin);

    const WinKeyResult winUp = sm.OnWinKeyUp(kLWin);
    EXPECT_EQ(winUp.action, WinKeyAction::PassThrough);
    EXPECT_FALSE(sm.IsWinHeld());
}

TEST(WinKeyStateMachine, HoldingWinDoesNotToggle) {
    WinKeyStateMachine sm;

    EXPECT_EQ(sm.OnWinKeyDown(kLWin, false).action, WinKeyAction::Suppress);
    EXPECT_EQ(sm.OnWinKeyDown(kLWin, true).action, WinKeyAction::Suppress);
    EXPECT_EQ(sm.OnWinKeyDown(kLWin, true).action, WinKeyAction::Suppress);

    const WinKeyResult up = sm.OnWinKeyUp(kLWin);
    EXPECT_EQ(up.action, WinKeyAction::ToggleMenu);
}

TEST(WinKeyStateMachine, OtherKeyBeforeWinPassesThrough) {
    WinKeyStateMachine sm;

    const WinKeyResult eDown = sm.OnOtherKeyDown(kEKey, false);
    EXPECT_EQ(eDown.action, WinKeyAction::PassThrough);
    EXPECT_FALSE(eDown.injectSuppressedWinDown);
    EXPECT_FALSE(sm.IsWinHeld());
}

TEST(WinKeyStateMachine, WinKeyReleaseWithoutPressPassesThrough) {
    WinKeyStateMachine sm;

    const WinKeyResult up = sm.OnWinKeyUp(kRWin);
    EXPECT_EQ(up.action, WinKeyAction::PassThrough);
    EXPECT_FALSE(sm.IsWinHeld());
}

TEST(WinKeyStateMachine, SequenceWinEWinR) {
    WinKeyStateMachine sm;

    EXPECT_EQ(sm.OnWinKeyDown(kLWin, false).action, WinKeyAction::Suppress);

    const WinKeyResult eDown = sm.OnOtherKeyDown(kEKey, false);
    EXPECT_EQ(eDown.action, WinKeyAction::PassThrough);
    EXPECT_TRUE(eDown.injectSuppressedWinDown);

    const WinKeyResult rDown = sm.OnOtherKeyDown(kRKey, false);
    EXPECT_EQ(rDown.action, WinKeyAction::PassThrough);
    EXPECT_FALSE(rDown.injectSuppressedWinDown);

    const WinKeyResult winUp = sm.OnWinKeyUp(kLWin);
    EXPECT_EQ(winUp.action, WinKeyAction::PassThrough);
    EXPECT_FALSE(sm.IsWinHeld());
}

TEST(WinKeyStateMachine, BothWinKeysTreatAsModifier) {
    WinKeyStateMachine sm;

    EXPECT_EQ(sm.OnWinKeyDown(kLWin, false).action, WinKeyAction::Suppress);

    const WinKeyResult rWinDown = sm.OnWinKeyDown(kRWin, false);
    EXPECT_EQ(rWinDown.action, WinKeyAction::PassThrough);
    EXPECT_TRUE(rWinDown.injectSuppressedWinDown);
    EXPECT_TRUE(sm.IsWinHeld());

    const WinKeyResult rWinUp = sm.OnWinKeyUp(kRWin);
    EXPECT_EQ(rWinUp.action, WinKeyAction::PassThrough);
    EXPECT_TRUE(sm.IsWinHeld());

    const WinKeyResult lWinUp = sm.OnWinKeyUp(kLWin);
    EXPECT_EQ(lWinUp.action, WinKeyAction::PassThrough);
    EXPECT_FALSE(sm.IsWinHeld());
}

} // namespace copysab
