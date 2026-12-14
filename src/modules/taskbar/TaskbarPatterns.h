#pragma once

namespace copysab {
namespace patterns {

// TODO: All patterns in this file are intentionally non-matching placeholders.
// They exist to exercise the symbol -> pattern fallback infrastructure, but they
// must be replaced with real signatures derived from disassembly / PDB symbols
// for the target OS builds before any hook can be installed safely.

// Target: CTaskListWnd::_GroupButtons / CTaskBand::GroupButtons
// Feature: control whether taskbar buttons are combined.
// Intended OS builds: Windows 10 22H2, Windows 11 23H2/24H2 (to be verified)
constexpr const char* kTaskListGroupButtons = "DE ?? BE EF ?A FE BA BE";

// Target: CTaskBtnGroup::SetText / CTaskListWnd::ButtonText
// Feature: show or hide button labels.
// Intended OS builds: Windows 10 22H2, Windows 11 23H2/24H2 (to be verified)
constexpr const char* kTaskBtnGroupSetText = "DE AD BE EF CA FE BA BE";

// Target: CTaskListWnd::SetIconSize / CTray::SetButtonWidth
// Feature: switch between small and large taskbar buttons.
// Intended OS builds: Windows 10 22H2, Windows 11 23H2/24H2 (to be verified)
constexpr const char* kTaskListSetIconSize = "DE AD BE EF 00 11 22 33";

// Target: CTrayNotify / TrayClockButton / CTrayClockWnd
// Feature: classic system tray behavior.
// Intended OS builds: Windows 10 22H2, Windows 11 23H2/24H2 (to be verified)
constexpr const char* kTrayNotifyInit = "DE AD BE EF 44 55 66 77";

} // namespace patterns
} // namespace copysab
