# Silent Failures Review — CopySAB

**Scope:** `src/` (excluding `src/tests`)  
**Date:** 2026-12-14  
**Tooling:** manual static review  

## Executive Summary

The codebase has a consistent pattern of logging errors but then continuing with degraded behavior. While most resource handles are managed with RAII, several key control flows silently ignore `HRESULT`, `GetLastError`, boolean results, and `std::future` states. The most dangerous silent failures are the loader stop sequence and the `CopySAB` DLL entry-point lifecycle, where ignored return values can leave Windows Explorer unstable.

## Findings

| Severity | Location | Problem | Recommended Fix |
|----------|----------|---------|-----------------|
| **Critical** | `src/core/CopySAB.cpp:19-38` | `StartHook` launches `Loader::Run()` via `std::async` and returns `true` immediately; the returned `std::future` status is never checked. `StopHook` waits only 5 seconds and discards the `wait_for` result. If init/shutdown is still running at DLL unload, threads continue executing unloaded code. | Wait for the future in `StartHook` and return the real init result. In `StopHook`, capture `wait_for` status; if it times out, log critical error and keep the DLL loaded until the loader stops. |
| **Critical** | `src/loader/main.cpp:229-239` | `CmdStop` calls `RunRemoteThread` for `StopHook` and `FreeLibrary` but ignores both return values. A failed stop still results in unloading. | Inspect the `StopHook` exit code. If it is non-zero, abort the stop sequence and report failure. Only call `FreeLibrary` after a successful stop. |
| **High** | `src/loader/main.cpp:126-140` | `RunRemoteThread` ignores the return value of `WaitForSingleObject` and `GetExitCodeThread`. If the remote thread times out, it still returns `exitCode` (initially zero), hiding the failure. | Check `waitResult == WAIT_OBJECT_0` and `GetExitCodeThread` success. Return an error code on timeout or failure. |
| **High** | `src/loader/main.cpp:142-163` | `InjectLibrary` calls `WriteProcessMemory` with `nullptr` for `lpNumberOfBytesWritten`. A partial write is not detected. | Pass a `SIZE_T` variable and verify that the number of bytes written equals the request size. |
| **High** | `src/core/Loader.cpp:255-312` | `Run()` ignores the boolean results of `InitializeTaskbarModule`, `InitializeStartMenuModule`, `InitializeExplorerModule`, `ApplyTaskbarSettings`, and `ApplyStartMenuSettings`. A partially initialized loader still sets `started_ = true`. | Aggregate module init results; if a required module fails, set `started_ = false` and stop cleanly. Propagate apply-settings results to the caller/log. |
| **High** | `src/core/Loader.cpp:377-429` | `HandleSetConfig` ignores the return value of `configManager_.Save` and the results of `ApplyTaskbarSettings`/`ApplyStartMenuSettings`. The client receives `success: true` even if the config could not be persisted or applied. | Check every save/apply result. Return an error response or at least include `rejectedKeys`/`applyErrors` in the success payload when something fails. |
| **High** | `src/modules/startmenu/StartMenuWindow.cpp:622-750` | `OnPaint` does not check the return values of `CreateCompatibleBitmap`, `SelectObject`, or `BitBlt`. If bitmap creation fails, the DC may be left in an inconsistent state and the frame is not rendered. | Check each GDI call. On bitmap/DC creation failure, skip painting and log an error. |
| **Medium** | `src/modules/startmenu/StartMenuWindow.cpp:83-86` | `GetPrimaryMonitorWorkArea` ignores the return value of `SystemParametersInfoW`. On failure it returns a zero `RECT`, causing the menu to be sized/positioned incorrectly. | Check the return value; if it fails, fall back to `GetMonitorInfo` or log and refuse to show the menu. |
| **Medium** | `src/modules/startmenu/StartMenuWindow.cpp:67-81` | `GetTaskbarStartButtonRect` ignores failures of `FindWindowExW` and `GetWindowRect`. It falls back to the whole taskbar rect silently. | Log a warning when the Start button rect cannot be determined; document the fallback behavior. |
| **Medium** | `src/core/Loader.cpp:445-469` | `HandleModuleToggle` ignores the boolean result of `ToggleModule`. If init or shutdown of a module fails, the response still reports the requested state. | Capture and return `ToggleModule` result; include the actual module state in the response. |
| **Medium** | `src/modules/startmenu/StartMenuModule.cpp:186-195` | `ApplyStartMenuSettings` overloads return a bool, but callers in `Loader.cpp` ignore it. | Check the return value and surface the failure to the pipe client or log it as an error. |
| **Medium** | `src/modules/startmenu/StartMenuWindow.cpp:469-509` | `OnKeyDown`/`OnChar` do not handle `VK_DOWN`/`VK_UP` or other navigation keys; unsupported input is silently swallowed. | Document the limited key handling or add navigation support; log unhandled keys during development builds. |
| **Medium** | `src/core/Logger.cpp:76-101` | `Logger::Init` silently falls back from `%ProgramData%` to `%TEMP%` and then to `.\`. The caller receives only a bool and cannot distinguish primary vs. fallback location. | Return the chosen path (out parameter) and emit a warning through `OutputDebugStringW` when a fallback is used. |
| **Medium** | `src/core/ConfigManager.cpp:226-247`, `286-307` | `Load()` returns default config when `GetConfigPath()` falls back to temp or fails. `GetConfigPath()` never logs why the primary location was unavailable. | Log the reason for each fallback step and expose the active config path to callers. |
| **Medium** | `src/loader/main.cpp:59-71` | `DefaultDllPath` returns just `CopySAB.dll` in the current directory when `GetModuleFileNameW` returns `MAX_PATH` (truncated). The truncation is silent. | Check for truncation; if the path does not fit, fail loudly instead of falling back. |
| **Medium** | `src/hooking/HookEngine.cpp:97-120` | `RemoveAll` continues even when `MH_DisableHook` or `MH_RemoveHook` fails, logging to stderr only. Hooks may remain active after the engine claims they are removed. | On failure, stop further operations and return `false` so the caller can abort shutdown. |
| **Medium** | `src/hooking/SymbolResolver.cpp:76-83`, `155-163` | `ShutdownIfUnused` and `Cleanup` ignore failures of `SymCleanup` and `SymUnloadModule64`. Symbol state may leak between load/unload cycles. | Log failures and propagate a failure status so the next init can decide whether to reset the resolver. |
| **Medium** | `src/modules/startmenu/StartMenuInterception.cpp:147-179` | `RunHookThread` signals `readyEvent` even if `SetWindowsHookExW` failed. `Start()` does detect this, but the thread continues running for a moment after reporting failure. | Signal `readyEvent` only after confirming the hook is installed, and exit the thread immediately on hook failure. |
| **Low** | `src/modules/startmenu/StartMenuWindow.cpp:121-139` | `Start()` creates a ready event but does not verify that the window thread actually set it before the timeout; it only checks the wait result. | Use a dedicated atomic flag for "window created successfully" in addition to the event. |
| **Low** | `src/core/PipeServer.cpp:315-348` | `WorkerThread` ignores failures inside `ServeClient` other than breaking the loop. A single bad request does not disconnect or log. | Log when `ServeClient` fails and continue accepting new clients. |
| **Low** | `src/modules/startmenu/StartMenuWindow.cpp:241-242` | `TranslateMessage` and `DispatchMessageW` return values are ignored. Unusual dispatch failures are hidden. | Check for `HWND` validity before dispatch; log `DispatchMessageW` failures in debug builds. |
| **Low** | `src/modules/explorer/ExplorerModule.cpp:37-62` | Optional hook paths log warnings but always return `true` from `InitializeExplorerModule`. Registry failures are explicitly non-fatal per ADR-002, but this is not obvious to callers. | Document the fail-safe policy in the header and return a richer status struct so callers know what succeeded. |
| **Low** | `src/modules/startmenu/StartMenuWindow.cpp:660-668` | `DrawTextW` return value is ignored. Text clipping or rendering errors are silent. | Check the return value and log a warning in debug builds. |
| **Low** | `src/modules/taskbar/TaskbarModule.cpp:75-78` | `InitializeTaskbarModule` returns a combined `ok` flag, but logs an "initialized" message even when some hooks failed. | Include the `ok` status in the log line and return a richer result to the loader. |
| **Low** | `src/core/Watchdog.cpp:88-130` | `RestartExplorer` ignores the return value of `GetEnvironmentVariableW` beyond a `C:\Windows` fallback. If the variable is truncated, the constructed path may be wrong. | Check for truncation and fail if `SystemRoot` cannot be determined safely. |

## Threading / Lifecycle Issues

| Severity | Location | Problem | Recommended Fix |
|----------|----------|---------|-----------------|
| **Critical** | `src/core/CopySAB.cpp:25-37` | `std::async` future is stored globally but its status is ignored on both start and stop. The async thread may outlive the DLL. | Use a `std::thread` with an explicit join or a future whose status is checked. Do not allow unload until the thread exits. |
| **High** | `src/modules/startmenu/StartMenuModule.cpp:147-182` | `ApplyStartMenuSettingsLocked` manually unlocks `g_mutex` before calling other functions and re-locks afterward. If an exception or early return occurs between unlock and lock, the mutex remains unlocked. | Use `std::unique_lock` with scoped re-locking via a helper or restructure to avoid manual unlock/lock. |
| **Medium** | `src/modules/startmenu/StartMenuWindow.cpp:145-165` | `Stop()` posts `WM_QUIT` to the thread and joins with no timeout. If the thread is hung, `Stop()` blocks indefinitely. | Use a join with a timeout; if it expires, log a critical error and consider terminating the thread only as a last resort. |
| **Medium** | `src/modules/startmenu/StartMenuInterception.cpp:119-141` | `Stop()` joins the hook thread with no timeout. A stuck `GetMessageW` loop will block shutdown. | Use `WaitForSingleObject` on the thread handle with a timeout before joining, and log if shutdown is delayed. |
| **Medium** | `src/core/PipeServer.cpp:171-187` | `Stop()` joins the worker thread unconditionally. If a synchronous client blocks inside `ReadFile`/`WriteFile`, shutdown can hang. | Combine `CancelIoEx` with a timed join, and log/abort if the thread does not stop. |

## RAII / Resource Leaks on Error Paths

| Severity | Location | Problem | Recommended Fix |
|----------|----------|---------|-----------------|
| **Medium** | `src/loader/main.cpp:112-124` | `GetExportRva` maps the DLL as a data file with `LoadLibraryExW`. If `GetProcAddress` fails, it still frees the library correctly, but if `LoadLibraryExW` succeeds and an exception occurs before `FreeLibrary`, the module leaks. | Wrap the mapping in a small RAII wrapper (e.g., `ScopedLibrary`). |
| **Low** | `src/modules/startmenu/StartMenuWindow.cpp:622-750` | GDI objects are released, but if an exception escapes from a drawing helper, the cleanup at the end of `OnPaint` is skipped. | Use `wil::unique_hdc`, `wil::unique_hbitmap`, or a small local RAII guard for HDC/HBITMAP/HBRUSH. |
| **Low** | `src/modules/startmenu/StartMenuWindow.cpp:424-453` | `ShowPowerMenu` creates an `HMENU`; every code path calls `DestroyMenu`, but an exception would leak it. | Wrap the menu in a small RAII handle wrapper. |
| **Low** | `src/modules/explorer/ContextMenuHooks.cpp:85-109` | Registry key opened with `RegCreateKeyExW` is closed on both success and failure paths. OK, but could be clearer with a `RegKey` RAII wrapper. | Adopt a `RegKey` RAII wrapper for all registry handles. |

## Top 5 Priorities

1. **Fix the `CopySAB` DLL lifecycle** — never unload while `Loader::Run()` or its worker threads are still active (`CopySAB.cpp`).
2. **Make `CmdStop` fail-safe** — verify `StopHook` success before calling `FreeLibrary` (`loader/main.cpp`).
3. **Propagate init/apply errors in `Loader::Run()`** — do not report "started" when modules or settings application failed (`Loader.cpp`).
4. **Check `HandleSetConfig` persistence/application results** — return an error response when save or apply fails (`Loader.cpp`).
5. **Add timeout + status checks to window/hook thread shutdown** — avoid infinite hangs in `StartMenuWindow::Stop` and `StartMenuInterception::Stop` (`StartMenuWindow.cpp`, `StartMenuInterception.cpp`).

## Updater Module Silent Failures (`src/updater/`)

| Severity | Location | Problem | Recommended Fix |
|----------|----------|---------|-----------------|
| **High** | `src/updater/UpdateDownloader.cpp:233-234` | `FlushFileBuffers(file.get())` return value is ignored. If the flush fails, the downloaded file may be incomplete on disk, yet it is moved to the final path and hash-verified. | Check the `FlushFileBuffers` result; on failure delete the temp file and return `false`. |
| **Medium** | `src/updater/Updater.cpp:93-95` | `TerminateProcess` result is ignored after an installer timeout. If termination fails, `msiexec` continues running while the function reports an error. | Check `TerminateProcess` success and log a warning if the installer process could not be stopped. |
| **Medium** | `src/updater/Updater.cpp:129-131` | When hash verification fails, `std::filesystem::remove(packagePath, ec)` is called but `ec` is not checked. A tampered package may remain on disk. | Check `ec` and log a warning if the tampered file cannot be deleted. |
| **Medium** | `src/updater/Updater.cpp:20-39` | `GetDownloadDirectory` silently falls back from `%ProgramData%`/`%TEMP%` to the current directory (`.`). The caller cannot tell that a fallback occurred. | Return the chosen directory to the caller and log each fallback step. |
| **Medium** | `src/updater/UpdateChecker.cpp:63` | `WinHttpSetTimeouts` return value is ignored. If timeout configuration fails, the request may hang with system defaults. | Check the result and fail the update check if timeouts cannot be set. |
| **Medium** | `src/updater/UpdateChecker.cpp:34-122` | `HttpsGetString` uses raw `HINTERNET` handles. If an exception is thrown or an early return is added later, the handles will leak. | Wrap all WinHTTP handles in the existing `WinHttpHandle` RAII class. |
| **Low** | `src/updater/UpdateChecker.cpp:34-122` | `out.clear()` happens only on the success path. If the function returns `false` after partial reads, the caller's string may contain stale data. Since the caller checks the bool, this is mostly safe, but still fragile. | Clear `out` at the start of the function so partial data is never returned. |
| **Low** | `src/updater/UpdateDownloader.cpp:42-47` | `GetTempDownloadPath` falls back to `target.wstring() + L".tmp"` if `GetTempFileNameW` fails, without logging the failure. | Log the fallback and the reason `GetTempFileNameW` failed. |
