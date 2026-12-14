# Taskbar Symbols Research — Windows 11 build 10.0.26300.10251 (x64)

**Date:** 2026-12-14  
**Scope:** Find real PDB symbols for Windows 11 taskbar detours (position, labels, grouping, button size, tray).  
**Constraint:** Do not modify `src/`; work in `tools/` and `docs/research/` only.

## Executive Summary

Microsoft **does not publish PDBs** for this Insider/Experimental build (`10.0.26300.10251`) on the public symbol server. All checked taskbar-related modules return **HTTP 404** for their PDB. Therefore there are **no RVA+undecorated_name dumps from PDB** for:

- `explorer.exe`
- `Taskbar.dll` (System32)
- `Taskbar.View.dll` (modern XAML taskbar)
- `SystemTray.dll` (modern XAML tray)
- `shell32.dll`, `twinui.dll`
- `twinui.pcshell.dll` — **not present** on this build; replaced by `Taskbar.View.dll` + `SystemTray.dll` under `MicrosoftWindows.Client.Core_cw5n1h2txyewy\`.

What we *do* have:

1. **Export-only symbols** from `explorer.exe`, `Taskbar.dll`, `shell32.dll`, etc. (very few useful exports).
2. **RTTI decorated names** embedded in `Taskbar.View.dll` and `SystemTray.dll`, which we extracted from the binary and undecorated with `dbghelp!UnDecorateSymbolName`. These give real class/method names for the new XAML taskbar implementation.
3. **Source-path strings** inside `Taskbar.dll` confirming the old taskband code paths still exist in this binary (`tasklistwnd.cpp`, `TaskGroup.cpp`, `IconContainer.cpp`, etc.).
4. **Settings/registry strings** (`taskbar-position`, `taskbar-alignment`, `stuckBottomLeft`, `stuckBottomRight`, `trayBottom`, `trayLeft`, `trayRight`) useful for locating the configuration readers even without PDB.

**Conclusion for CopySAB:** detours must be based on **pattern scanning / RTTI cross-reference / COM interface hooking**, not on PDB-resolved symbol names. The easiest first target is the **modern XAML taskbar in `Taskbar.View.dll`** because it exposes many method names via RTTI.

---

## Tools Created

| Tool | Path | Purpose |
|------|------|---------|
| `symdump.exe` | `tools/symdump.cpp` + `tools/build-symdump.cmd` | Enumerate dbghelp symbols for a module + mask, output `RVA<TAB>undecorated_name`. |
| `checkpdb.dll` | `tools/checkpdb/Program.cs` | Read the PE CodeView debug directory and HEAD-request the PDB from `https://msdl.microsoft.com/download/symbols`. |
| `stringsx.dll` | `tools/stringsx/Program.cs` | Extract ASCII and UTF-16LE strings from a PE file with filters. |
| `undnamecs.dll` | `tools/undnamecs/Program.cs` | Batch-undecorate C++ decorated names using `dbghelp!UnDecorateSymbolName`. |

Build helpers:

- `tools/build-symdump.cmd` — compiles `symdump.cpp` with `cl /MT /EHsc /W4 /Ox ... dbghelp.lib` after `vcvars64.bat`.
- C# projects (`checkpdb`, `stringsx`, `undnamecs`) build with `dotnet build <name>.csproj -c Release` and run with `dotnet <name>.dll ...`.

---

## PDB Availability Check

| Module | File version | PDB name | GUID | Age | MSDL status |
|--------|--------------|----------|------|-----|-------------|
| `C:\Windows\explorer.exe` | 10.0.26100.1441 | `explorer.pdb` | `06f7da19-5edb-38ac-371d-37e9884d086b` | 1 | **404 Not Found** |
| `C:\Windows\System32\Taskbar.dll` | 10.0.10011.16384 | `Taskbar.pdb` | `786a3a16-1d8f-a48d-74b7-d7ee48508a9d` | 1 | **404 Not Found** |
| `C:\Windows\System32\shell32.dll` | (base 26100) | `shell32.pdb` | `dc40df62-b945-ab9b-2f6b-f7f5036f43eb` | 1 | **404 Not Found** |
| `C:\Windows\System32\twinui.dll` | (base 26100) | *CodeView entry present* | — | — | **404 Not Found** |
| `C:\Windows\SystemApps\MicrosoftWindows.Client.Core_cw5n1h2txyewy\Taskbar.View.dll` | 2610.27000.0.0 | `Taskbar.View.pdb` | `f0063490-8704-4ee4-af8d-328edfb47bc5` | 1 | **404 Not Found** |
| `C:\Windows\SystemApps\MicrosoftWindows.Client.Core_cw5n1h2txyewy\SystemTray.dll` | 2610.23000.0.0 | `SystemTray.pdb` | `adbb1022-e749-4c0a-9a30-2251bcf8fd3d` | 1 | **404 Not Found** |
| `C:\Windows\SystemApps\MicrosoftWindows.Client.Core_cw5n1h2txyewy\StartMenu.dll` | (base 26100) | `StartMenu.pdb` | `baa78a69-f2c9-4297-aff3-d81604f5bc12` | 1 | **404 Not Found** |

The symbol cache `C:\symbols` remained empty after all attempts. `curl -I https://msdl.microsoft.com/download/symbols` returns HTTP 200, so the server is reachable; the requested PDBs simply are not published for this build.

---

## Export-Only Symbols (dbghelp fallback)

When PDB is missing, `SymEnumSymbols` falls back to the export table. Useful exports are minimal:

### `explorer.exe`
Only one non-export symbol resolved:

```
0000000000270980	g_trayTriageBlock
```

Masks `CTaskBand::*`, `CTaskListWnd::*`, `CTaskBtnGroup::*`, `CTrayNotify::*`, `*Taskbar*` returned **0 matches**.

### `Taskbar.dll` (System32)
```
0000000000088AE0	DllGetClassObject
0000000000088B30	DllCanUnloadNow
00000000000DF120	DllGetActivationFactory
```

### `Taskbar.View.dll`
```
00000000001858D0	DllCanUnloadNow
00000000002A9010	DllGetActivationFactory
```

### `SystemTray.dll`
```
0000000000006310	DllCanUnloadNow
0000000000006340	DllGetActivationFactory
```

These are useless for direct detour targeting.

---

## Real Names Recovered from RTTI / Strings

Because PDBs are absent, we recovered real implementation names from **decorated RTTI strings** left in the new XAML DLLs. The decorated names were extracted with `stringsx`, stripped of a trailing `@`, and undecorated with `undnamecs` (`dbghelp!UnDecorateSymbolName`).

### Notable classes in `Taskbar.View.dll`

All live in namespace `winrt::Taskbar::implementation`:

- `TaskbarFrame`
- `TaskbarController`
- `TaskbarConfiguration`
- `ViewCoordinator`
- `TaskListButton`
- `HoverFlyoutController`
- `TaskbarEdgeGestureManager`
- `TaskbarIconCensus`
- `TaskbarCollapsibleItemsCollection`

### Method names directly relevant to MVP features

| Feature | Recovered real method name | Notes |
|---------|---------------------------|-------|
| **Position / alignment** | `TaskbarFrame::OnAlignmentChanged(void)` | Fired when taskbar alignment changes (center vs leading/left). |
| **Orientation** | `TaskbarFrame::OnOrientationChanged(...)` | Reacts to device orientation; may affect top/side layouts. |
| **Grouping** | `TaskbarFrame::OnGroupingModeChanged(void)` | Fired when window grouping policy changes. |
| **Button size / small icons** | `TaskbarFrame::UpdateIsSmallFrame(bool)` | Toggles small/large frame. |
| **Button interaction** | `TaskbarFrame::UpdateTaskbarButtonInteractionMode(void)` | Likely switches between combined/expanded labels. |
| **Taskbar location** | `TaskbarFrame::UpdateTaskbarLocation(void)` | **Primary candidate for edge-position detour.** |
| **Shell-view integration** | `TaskbarController::UpdateIconConfiguration(void)` | Reacts to icon/badge settings. |
| **Active item** | `TaskbarController::UpdateActiveTaskListItem(void)` | Tracks active button. |
| **Button metadata** | `TaskListButton::GetPositionInSet(void)`<br>`TaskListButton::GetSizeOfSet(void)` | UIA position info; useful for label/expand logic. |
| **Launch list** | `TaskbarFrame::TryFindStartButton`<br>`TaskbarFrame::TryFindSystemTray`<br>`TaskbarFrame::TryFindOverflowButton`<br>`TaskbarFrame::TryFindMruButton` | Named element lookups. |
| **Animation/transition** | `TaskbarFrame::SetRepositionAnimations`<br>`TaskbarFrame::StartRelocationAnimation`<br>`TaskbarFrame::DisableTransitionAnimations` | Layout change animations. |

### Interesting strings from `Taskbar.dll` (old taskband code)

Source-file paths confirm the legacy implementation still ships:

```
pcshell\shell\taskbar\taskband2\tasklistwnd.cpp
pcshell\shell\taskbar\taskband2\TaskGroup.cpp
pcshell\shell\taskbar\taskband2\IconContainer.cpp
pcshell\shell\taskbar\taskband2\NotifyIconUtilities.cpp
pcshell\shell\taskbar\dll\pearl.cpp
pcshell\shell\taskbar\dll\TrayImmersiveShellProxy.cpp
```

State/feature flag strings:

```
taskbarInstantiated
tasklistState
taskbandState
systrayToolbarState
pearlButtonState
showDesktopButtonState
notificationCenterButtonState
searchButtonState
taskViewButtonState
controlCenterButtonState
clockButtonState
keyboardButtonState
imeButtonState
```

Registry/setting strings:

```
taskbar-position
taskbar-alignment
stuckBottomLeft
stuckBottomRight
trayBottom
trayLeft
trayRight
```

### `SystemTray.dll` RTTI names

- `winrt::SystemTray::implementation::SystemTrayController`
- `winrt::SystemTray::implementation::SystemTrayFrame`
- `winrt::SystemTray::implementation::StackConfiguration`
- `winrt::SystemTray::implementation::IconConfiguration`
- `winrt::SystemTray::implementation::NotificationAreaOverflow`
- `winrt::SystemTray::implementation::ClockSystemTrayIconDataModel::IsShortenedDateTimeAllowedByPolicy`
- `winrt::SystemTray::implementation::ClockSystemTrayIconDataModel2::IsShortenedDateTimeAllowedByPolicy`

---

## Per-Feature Assessment & Recommended Attack Order

| Priority | Feature | PDB available? | Real symbols known? | Practical path |
|----------|---------|----------------|---------------------|----------------|
| 1 | **Taskbar edge position** (bottom/right/left/top) | No | Partial (method names from RTTI) | Hook `TaskbarFrame::UpdateTaskbarLocation` / `OnOrientationChanged` in `Taskbar.View.dll`; also patch registry reader around `taskbar-position` / `stuckBottomLeft` strings in `Taskbar.dll`. |
| 2 | **Taskbar alignment** (center vs leading/left) | No | Yes — `TaskbarFrame::OnAlignmentChanged` | Detour in `Taskbar.View.dll`; easier than position because alignment is already a binary setting in modern taskbar. |
| 3 | **Combine/expand buttons + labels** | No | Partial — `OnGroupingModeChanged`, `UpdateTaskbarButtonInteractionMode`, `TaskListButton::GetPositionInSet` | Hook grouping-mode change and interaction-mode change; use `TaskListButton` RTTI to find vtable. |
| 4 | **Small/large taskbar buttons** | No | Yes — `TaskbarFrame::UpdateIsSmallFrame(bool)` | Direct detour candidate. |
| 5 | **Tray / overflow / clock** | No | Partial — `SystemTray.dll` classes | Hook `SystemTrayController` / `SystemTrayFrame`; harder because fewer RTTI names. |

### Recommended first detour

**`TaskbarFrame::UpdateTaskbarLocation` in `Taskbar.View.dll`** is the best first real detour:

- Name is known from RTTI.
- It is the natural choke point for position changes.
- The modern taskbar is loaded via `DllGetActivationFactory`, so the DLL base can be obtained at runtime and the method located by scanning for its decorated RTTI name (`?UpdateTaskbarLocation@TaskbarFrame@implementation@Taskbar@winrt@@QEAAHXZ` or similar) and walking to the vtable.

### Fallback strategy when PDB is unavailable

1. **RTTI scan** — search `.rdata` for decorated class/method names, then use the RTTI `CompleteObjectLocator` chain to reach the vftable and method pointers.
2. **String XREF** — locate unique strings (e.g. `"taskbar-position"`, `"stuckBottomLeft"`) and backtrack to the functions reading them.
3. **COM hooking** — hook `DllGetActivationFactory` / `DllGetClassObject` to intercept object creation, then vtable-swap interfaces such as `ITaskbarFrame`, `ITaskbarController`, `ITaskListButton`.
4. **Signature scanning** — build byte signatures around unique instruction sequences found while debugging the above entry points.

---

## Files Committed

Only source/build files are kept in the repo; intermediate dumps and build artifacts were discarded after analysis.

- `tools/symdump.cpp` — C++ symbol enumerator.
- `tools/build-symdump.cmd` — build script for `symdump.exe`.
- `tools/checkpdb/Program.cs` + `tools/checkpdb/checkpdb.csproj` — PDB availability checker.
- `tools/stringsx/Program.cs` + `tools/stringsx/stringsx.csproj` — ASCII/UTF-16 string extractor.
- `tools/undnamecs/Program.cs` + `tools/undnamecs/undnamecs.csproj` — batch C++ name undecorator.
- `docs/research/taskbar-symbols-26300.md` — this report.

---

## Conclusion

- **No PDBs are available** from Microsoft for the taskbar-related modules on Windows 11 build `10.0.26300.10251`.
- The old `twinui.pcshell.dll` no longer exists; the modern taskbar is split into `Taskbar.View.dll` and `SystemTray.dll`.
- We recovered **real implementation names** from RTTI in `Taskbar.View.dll`, giving us concrete detour targets such as `TaskbarFrame::UpdateTaskbarLocation`, `TaskbarFrame::OnAlignmentChanged`, `TaskbarFrame::UpdateIsSmallFrame`, and `TaskbarFrame::OnGroupingModeChanged`.
- The recommended next step for CopySAB is to implement **pattern/RTTI-based resolution** for these methods and prototype a detour on `TaskbarFrame::UpdateTaskbarLocation` to prove the approach.
