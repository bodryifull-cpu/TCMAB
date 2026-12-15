#pragma once

namespace copysab {

// Registry-based mechanism for the classic Windows 11 context menu.
// Creates HKCU\Software\Classes\CLSID\{86ca1aa0-34aa-4e8b-a509-50c905bae2a2}\InprocServer32
// with an empty default value. Explorer restart is required for the change to take effect.
bool EnableClassicContextMenuViaRegistry(bool* restartRequired = nullptr);
bool DisableClassicContextMenuViaRegistry(bool* restartRequired = nullptr);
bool IsClassicContextMenuEnabled();

} // namespace copysab
