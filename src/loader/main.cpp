// tcmab-loader: CLI that loads TCMAB.dll into explorer.exe and controls it.
//
// Commands:
//   run [dllPath]      Inject TCMAB.dll into explorer.exe and call StartHook.
//   watch [dllPath]    Resident loop: inject into explorer whenever needed.
//   apply [dllPath]    run + restart Explorer via IPC.
//   stop [dllPath]     Signal watch mode to exit, then stop and unload the DLL.
//   status [dllPath]   Report whether TCMAB.dll is loaded in explorer.exe.
//   install [dllPath]  Register autorun (HKCU Run key) for "watch" command.
//   uninstall          Remove autorun registration.

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>
#include <dbghelp.h>

#include "AutorunCommand.h"
#include "PathValidation.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

constexpr wchar_t kDllFileName[] = L"TCMAB.dll";
constexpr wchar_t kExplorerName[] = L"explorer.exe";
constexpr wchar_t kRunKeyPath[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t kRunValueName[] = L"TCMAB";
constexpr wchar_t kStopEventName[] = L"Local\\TCMAB_StopWatch";
constexpr DWORD kWatchIntervalMs = 5000;

class Handle {
public:
    Handle() = default;
    explicit Handle(HANDLE h) : m_handle(h) {}
    ~Handle() { Reset(); }

    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;

    Handle(Handle&& other) noexcept : m_handle(other.m_handle) { other.m_handle = nullptr; }
    Handle& operator=(Handle&& other) noexcept {
        if (this != &other) {
            Reset();
            m_handle = other.m_handle;
            other.m_handle = nullptr;
        }
        return *this;
    }

    void Reset(HANDLE h = nullptr) {
        if (m_handle != nullptr && m_handle != INVALID_HANDLE_VALUE) {
            CloseHandle(m_handle);
        }
        m_handle = h;
    }

    HANDLE Get() const { return m_handle; }
    explicit operator bool() const { return m_handle != nullptr && m_handle != INVALID_HANDLE_VALUE; }

private:
    HANDLE m_handle = nullptr;
};

std::wstring DefaultDllPath() {
    wchar_t exePath[MAX_PATH] = {};
    const DWORD len = GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    if (len == 0 || len == MAX_PATH) {
        return kDllFileName;
    }
    std::wstring path(exePath);
    const size_t slash = path.find_last_of(L"\\/");
    if (slash != std::wstring::npos) {
        path.erase(slash + 1);
    }
    return path + kDllFileName;
}

DWORD FindProcessId(const wchar_t* exeName) {
    const Handle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
    if (!snapshot) {
        return 0;
    }

    PROCESSENTRY32W entry = {};
    entry.dwSize = sizeof(entry);
    if (!Process32FirstW(snapshot.Get(), &entry)) {
        return 0;
    }
    do {
        if (_wcsicmp(entry.szExeFile, exeName) == 0) {
            return entry.th32ProcessID;
        }
    } while (Process32NextW(snapshot.Get(), &entry));
    return 0;
}

uintptr_t FindModuleBase(DWORD pid, const wchar_t* moduleName) {
    const Handle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid));
    if (!snapshot) {
        return 0;
    }

    MODULEENTRY32W entry = {};
    entry.dwSize = sizeof(entry);
    if (!Module32FirstW(snapshot.Get(), &entry)) {
        return 0;
    }
    do {
        if (_wcsicmp(entry.szModule, moduleName) == 0) {
            return reinterpret_cast<uintptr_t>(entry.modBaseAddr);
        }
    } while (Module32NextW(snapshot.Get(), &entry));
    return 0;
}

// RVA of an exported function, resolved by parsing the PE export table.
// GetProcAddress does not work on LOAD_LIBRARY_AS_DATAFILE mappings, so
// walk the export directory manually via dbghelp RVA translation.
uintptr_t GetExportRva(const std::wstring& dllPath, const char* exportName) {
    const Handle file(CreateFileW(dllPath.c_str(), GENERIC_READ, FILE_SHARE_READ,
                                  nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (!file) {
        return 0;
    }
    const Handle mapping(CreateFileMappingW(file.Get(), nullptr, PAGE_READONLY, 0, 0, nullptr));
    if (!mapping) {
        return 0;
    }
    void* base = MapViewOfFile(mapping.Get(), FILE_MAP_READ, 0, 0, 0);
    if (base == nullptr) {
        return 0;
    }

    uintptr_t rva = 0;
    PIMAGE_NT_HEADERS nt = ImageNtHeader(base);
    if (nt != nullptr) {
        const DWORD exportRva =
            nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT].VirtualAddress;
        auto* exports = static_cast<PIMAGE_EXPORT_DIRECTORY>(
            ImageRvaToVa(nt, base, exportRva, nullptr));
        if (exports != nullptr) {
            auto* names = static_cast<DWORD*>(ImageRvaToVa(nt, base, exports->AddressOfNames, nullptr));
            auto* ordinals = static_cast<WORD*>(ImageRvaToVa(nt, base, exports->AddressOfNameOrdinals, nullptr));
            auto* functions = static_cast<DWORD*>(ImageRvaToVa(nt, base, exports->AddressOfFunctions, nullptr));
            if (names != nullptr && ordinals != nullptr && functions != nullptr) {
                for (DWORD i = 0; i < exports->NumberOfNames; ++i) {
                    const char* name = static_cast<const char*>(ImageRvaToVa(nt, base, names[i], nullptr));
                    if (name != nullptr && strcmp(name, exportName) == 0) {
                        rva = functions[ordinals[i]];
                        break;
                    }
                }
            }
        }
    }

    UnmapViewOfFile(base);
    return rva;
}

DWORD RunRemoteThread(HANDLE process, uintptr_t address, void* param) {
    if (address == 0) {
        return ERROR_INVALID_ADDRESS;
    }
    const Handle thread(CreateRemoteThread(
        process, nullptr, 0,
        reinterpret_cast<LPTHREAD_START_ROUTINE>(address), param, 0, nullptr));
    if (!thread) {
        return GetLastError();
    }

    constexpr DWORD kRemoteThreadTimeoutMs = 30000;
    const DWORD waitResult = WaitForSingleObject(thread.Get(), kRemoteThreadTimeoutMs);
    if (waitResult != WAIT_OBJECT_0) {
        return ERROR_TIMEOUT;
    }

    DWORD exitCode = 0;
    if (!GetExitCodeThread(thread.Get(), &exitCode)) {
        return GetLastError();
    }
    return exitCode;
}

DWORD InjectLibrary(HANDLE process, const std::wstring& dllPath) {
    if (dllPath.size() >= MAX_PATH) {
        return ERROR_BUFFER_OVERFLOW;
    }

    constexpr size_t kMaxBytes = (MAX_PATH + 1) * sizeof(wchar_t);
    const size_t bytes = (dllPath.size() + 1) * sizeof(wchar_t);
    if (bytes == 0 || bytes > kMaxBytes) {
        return ERROR_BUFFER_OVERFLOW;
    }

    LPVOID remotePath = VirtualAllocEx(process, nullptr, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (remotePath == nullptr) {
        return GetLastError();
    }

    DWORD result = ERROR_SUCCESS;
    SIZE_T bytesWritten = 0;
    if (!WriteProcessMemory(process, remotePath, dllPath.c_str(), bytes, &bytesWritten) ||
        bytesWritten != bytes) {
        result = GetLastError();
    } else {
        const uintptr_t loadLibrary =
            reinterpret_cast<uintptr_t>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW"));
        const DWORD threadExit = RunRemoteThread(process, loadLibrary, remotePath);
        if (threadExit == 0) {
            result = ERROR_MOD_NOT_FOUND; // LoadLibraryW returned NULL remotely.
        }
    }

    VirtualFreeEx(process, remotePath, 0, MEM_RELEASE);
    return result;
}

Handle OpenExplorer(DWORD* outPid) {
    const DWORD pid = FindProcessId(kExplorerName);
    if (pid == 0) {
        return Handle();
    }
    Handle process(OpenProcess(
        PROCESS_CREATE_THREAD | PROCESS_VM_OPERATION | PROCESS_VM_WRITE |
            PROCESS_VM_READ | PROCESS_QUERY_INFORMATION,
        FALSE, pid));
    if (outPid != nullptr) {
        *outPid = pid;
    }
    return process;
}

struct CoreLoadResult {
    DWORD pid = 0;
    DWORD error = ERROR_SUCCESS;
    bool alreadyLoaded = false;
};

// Injects TCMAB.dll into explorer.exe and calls StartHook when it is not
// already loaded. Returns the pid of the explorer instance and an error code.
// On success the DLL is active in explorer.exe.
CoreLoadResult EnsureCoreLoaded(const std::wstring& dllPath) {
    CoreLoadResult result;
    result.pid = FindProcessId(kExplorerName);
    if (result.pid == 0) {
        result.error = ERROR_NOT_FOUND;
        return result;
    }

    Handle process = OpenExplorer(&result.pid);
    if (!process) {
        result.error = GetLastError();
        return result;
    }

    if (FindModuleBase(result.pid, kDllFileName) != 0) {
        result.alreadyLoaded = true;
        return result;
    }

    DWORD error = InjectLibrary(process.Get(), dllPath);
    if (error != ERROR_SUCCESS) {
        result.error = error;
        return result;
    }

    const uintptr_t base = FindModuleBase(result.pid, kDllFileName);
    const uintptr_t startHookRva = GetExportRva(dllPath, "StartHook");
    if (base == 0 || startHookRva == 0) {
        result.error = ERROR_PROC_NOT_FOUND;
        return result;
    }

    result.error = RunRemoteThread(process.Get(), base + startHookRva, nullptr);
    return result;
}

struct RunCommandArgs {
    std::wstring dllPath;
    bool allowAnyPath = false;
};

RunCommandArgs ParseRunArgs(int argc, wchar_t* argv[], int commandIndex) {
    RunCommandArgs args;
    args.dllPath = DefaultDllPath();
    bool pathSet = false;
    for (int i = commandIndex + 1; i < argc; ++i) {
        if (std::wcscmp(argv[i], L"--allow-any-path") == 0) {
            args.allowAnyPath = true;
        } else if (!pathSet) {
            args.dllPath = argv[i];
            pathSet = true;
        }
    }
    return args;
}

bool ValidateDllPath(const std::wstring& dllPath, bool allowAnyPath) {
    if (!allowAnyPath) {
        const std::vector<std::wstring> trustedDirs = tcmab::GetTrustedDllDirectories();
        if (!tcmab::IsTrustedDllPath(dllPath, trustedDirs)) {
            fwprintf(stderr,
                     L"DLL path is not in a trusted location. Use --allow-any-path only for debugging.\n");
            return false;
        }
    } else {
        fwprintf(stderr, L"Warning: --allow-any-path disables DLL path validation\n");
    }
    return true;
}

int CmdRun(const std::wstring& dllPath, bool allowAnyPath) {
    if (!ValidateDllPath(dllPath, allowAnyPath)) {
        return 1;
    }

    const CoreLoadResult result = EnsureCoreLoaded(dllPath);
    if (result.error != ERROR_SUCCESS || result.alreadyLoaded) {
        if (result.error == ERROR_NOT_FOUND) {
            fwprintf(stderr, L"explorer.exe not found\n");
        } else if (result.alreadyLoaded) {
            fwprintf(stderr, L"TCMAB.dll is already loaded in explorer.exe\n");
        } else if (result.error == ERROR_PROC_NOT_FOUND) {
            fwprintf(stderr, L"failed to resolve StartHook\n");
        } else {
            fwprintf(stderr, L"injection/StartHook failed: %lu\n", result.error);
        }
        return 1;
    }

    wprintf(L"TCMAB started in explorer.exe (pid %lu), StartHook exit=%lu\n", result.pid, result.error);
    return 0;
}

Handle OpenStopEvent(DWORD desiredAccess) {
    HANDLE event = OpenEventW(desiredAccess, FALSE, kStopEventName);
    if (event != nullptr) {
        return Handle(event);
    }
    event = CreateEventW(nullptr, TRUE, FALSE, kStopEventName);
    return Handle(event);
}

int CmdStop(const std::wstring& dllPath) {
    const Handle stopEvent = OpenStopEvent(EVENT_MODIFY_STATE);
    if (stopEvent) {
        SetEvent(stopEvent.Get());
        Sleep(1000);
        ResetEvent(stopEvent.Get());
    }

    DWORD pid = 0;
    const Handle process = OpenExplorer(&pid);
    if (!process) {
        if (pid == 0) {
            fwprintf(stderr, L"explorer.exe not found\n");
        } else {
            fwprintf(stderr, L"OpenProcess(%lu) failed: %lu\n", pid, GetLastError());
        }
        return 1;
    }

    const uintptr_t base = FindModuleBase(pid, kDllFileName);
    if (base == 0) {
        fwprintf(stderr, L"TCMAB.dll is not loaded in explorer.exe\n");
        return 1;
    }

    const uintptr_t stopHookRva = GetExportRva(dllPath, "StopHook");
    if (stopHookRva == 0) {
        fwprintf(stderr, L"StopHook export not found; refusing unsafe unload\n");
        return 1;
    }

    const DWORD stopResult = RunRemoteThread(process.Get(), base + stopHookRva, nullptr);
    if (stopResult != ERROR_SUCCESS) {
        fwprintf(stderr,
                 L"StopHook failed in explorer.exe (pid %lu) with code %lu; DLL was NOT unloaded\n",
                 pid, stopResult);
        return 1;
    }

    const uintptr_t freeLibrary =
        reinterpret_cast<uintptr_t>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "FreeLibrary"));
    const DWORD freeResult = RunRemoteThread(process.Get(), freeLibrary, reinterpret_cast<void*>(base));
    if (freeResult == 0) {
        fwprintf(stderr,
                 L"FreeLibrary failed in explorer.exe (pid %lu); DLL may still be loaded\n",
                 pid);
        return 1;
    }
    if (freeResult != 1) {
        fwprintf(stderr,
                 L"FreeLibrary returned unexpected code %lu in explorer.exe (pid %lu)\n",
                 freeResult, pid);
        return 1;
    }

    wprintf(L"TCMAB stopped in explorer.exe (pid %lu)\n", pid);
    return 0;
}

int CmdStatus() {
    const DWORD pid = FindProcessId(kExplorerName);
    if (pid == 0) {
        fwprintf(stderr, L"explorer.exe not found\n");
        return 1;
    }
    const uintptr_t base = FindModuleBase(pid, kDllFileName);
    wprintf(L"explorer.exe pid=%lu, TCMAB.dll %s\n", pid, base != 0 ? L"LOADED" : L"not loaded");
    return base != 0 ? 0 : 2;
}

int CmdInstall(const std::wstring& dllPath) {
    wchar_t exePath[MAX_PATH] = {};
    if (GetModuleFileNameW(nullptr, exePath, MAX_PATH) == 0) {
        fwprintf(stderr, L"GetModuleFileNameW failed: %lu\n", GetLastError());
        return 1;
    }

    const std::wstring command = tcmab::BuildAutorunCommand(exePath, dllPath);

    HKEY key = nullptr;
    LSTATUS status = RegCreateKeyExW(HKEY_CURRENT_USER, kRunKeyPath, 0, nullptr, 0,
                                     KEY_SET_VALUE, nullptr, &key, nullptr);
    if (status != ERROR_SUCCESS) {
        fwprintf(stderr, L"RegCreateKeyExW failed: %ld\n", status);
        return 1;
    }
    status = RegSetValueExW(key, kRunValueName, 0, REG_SZ,
                            reinterpret_cast<const BYTE*>(command.c_str()),
                            static_cast<DWORD>((command.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(key);
    if (status != ERROR_SUCCESS) {
        fwprintf(stderr, L"RegSetValueExW failed: %ld\n", status);
        return 1;
    }
    wprintf(L"autorun registered: %s\n", command.c_str());
    return 0;
}

constexpr wchar_t kClsidOverride1[] =
    L"Software\\Classes\\CLSID\\{86ca1aa0-34aa-4e8b-a509-50c905bae2a2}";
constexpr wchar_t kClsidOverride2[] =
    L"Software\\Classes\\CLSID\\{51668040-5e31-4023-bbe3-149163bd80f1}";

// Deletes the CLSID overrides and the autorun value under every loaded user
// hive. MSI custom actions run as SYSTEM, where HKEY_CURRENT_USER is the
// SYSTEM hive — so walk HKEY_USERS instead of touching the caller's HKCU.
void DeleteOverridesInAllUserHives() {
    wchar_t name[256] = {};
    DWORD index = 0;
    while (RegEnumKeyW(HKEY_USERS, index, name, static_cast<DWORD>(std::size(name))) ==
           ERROR_SUCCESS) {
        // Real user hives look like S-1-5-21-... (skip .DEFAULT, *_Classes, S-1-5-18/19/20).
        if (wcsncmp(name, L"S-1-5-21-", 9) == 0 && wcsstr(name, L"_Classes") == nullptr) {
            HKEY hive = nullptr;
            if (RegOpenKeyExW(HKEY_USERS, name, 0, KEY_ALL_ACCESS, &hive) == ERROR_SUCCESS) {
                RegDeleteTreeW(hive, kClsidOverride1);
                RegDeleteTreeW(hive, kClsidOverride2);
                HKEY runKey = nullptr;
                if (RegOpenKeyExW(hive, kRunKeyPath, 0, KEY_SET_VALUE, &runKey) == ERROR_SUCCESS) {
                    RegDeleteValueW(runKey, kRunValueName);
                    RegCloseKey(runKey);
                }
                RegCloseKey(hive);
            }
        }
        ++index;
    }
}

int CmdUninstall() {
    // Revert the classic context menu keys for all users, regardless of
    // whether the core is loaded or which account invoked us (SYSTEM in MSI).
    DeleteOverridesInAllUserHives();
    RegDeleteTreeW(HKEY_CURRENT_USER, kClsidOverride1);
    RegDeleteTreeW(HKEY_CURRENT_USER, kClsidOverride2);

    HKEY key = nullptr;
    LSTATUS status = RegOpenKeyExW(HKEY_CURRENT_USER, kRunKeyPath, 0, KEY_SET_VALUE, &key);
    if (status == ERROR_FILE_NOT_FOUND) {
        wprintf(L"autorun not registered\n");
        return 0;
    }
    if (status != ERROR_SUCCESS) {
        fwprintf(stderr, L"RegOpenKeyExW failed: %ld\n", status);
        return 1;
    }
    status = RegDeleteValueW(key, kRunValueName);
    RegCloseKey(key);
    if (status == ERROR_SUCCESS || status == ERROR_FILE_NOT_FOUND) {
        wprintf(L"autorun removed\n");
        return 0;
    }
    fwprintf(stderr, L"RegDeleteValueW failed: %ld\n", status);
    return 1;
}

// Sends one IPC frame to the running core and returns its response payload.
// Empty string on any failure.
std::wstring SendPipeRequest(const char* jsonRequest) {
    const Handle pipe(CreateFileW(L"\\\\.\\pipe\\TCMAB_v1", GENERIC_READ | GENERIC_WRITE,
                                  0, nullptr, OPEN_EXISTING, 0, nullptr));
    if (!pipe) {
        return {};
    }

    const DWORD payloadLen = static_cast<DWORD>(strlen(jsonRequest));
    uint8_t frame[4] = {
        static_cast<uint8_t>(payloadLen), static_cast<uint8_t>(payloadLen >> 8),
        static_cast<uint8_t>(payloadLen >> 16), static_cast<uint8_t>(payloadLen >> 24)};
    DWORD written = 0;
    if (!WriteFile(pipe.Get(), frame, 4, &written, nullptr) ||
        !WriteFile(pipe.Get(), jsonRequest, payloadLen, &written, nullptr)) {
        return {};
    }
    FlushFileBuffers(pipe.Get());

    uint8_t lenBuf[4] = {};
    DWORD read = 0;
    if (!ReadFile(pipe.Get(), lenBuf, 4, &read, nullptr) || read != 4) {
        return {};
    }
    const DWORD respLen = static_cast<DWORD>(lenBuf[0]) | (static_cast<DWORD>(lenBuf[1]) << 8) |
                          (static_cast<DWORD>(lenBuf[2]) << 16) | (static_cast<DWORD>(lenBuf[3]) << 24);
    if (respLen == 0 || respLen > 1024 * 1024) {
        return {};
    }
    std::string response(respLen, '\0');
    DWORD totalRead = 0;
    while (totalRead < respLen) {
        if (!ReadFile(pipe.Get(), response.data() + totalRead, respLen - totalRead, &read, nullptr)) {
            return {};
        }
        if (read == 0) {
            return {};
        }
        totalRead += read;
    }

    // Response is UTF-8 JSON; widen for printing.
    const int wideLen = MultiByteToWideChar(CP_UTF8, 0, response.data(), static_cast<int>(response.size()), nullptr, 0);
    if (wideLen <= 0) {
        return {};
    }
    std::wstring wide(static_cast<size_t>(wideLen), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, response.data(), static_cast<int>(response.size()), wide.data(), wideLen);
    return wide;
}

// apply = run + restart Explorer via IPC so registry changes take effect.
int CmdApply(const RunCommandArgs& args) {
    int runResult = CmdRun(args.dllPath, args.allowAnyPath);
    if (runResult != 0) {
        // "Already loaded" is fine for apply -- the goal is an active core.
        const DWORD pid = FindProcessId(L"explorer.exe");
        if (pid == 0 || FindModuleBase(pid, L"TCMAB.dll") == 0) {
            return runResult;
        }
        wprintf(L"core already active, continuing with restart\n");
    }

    Sleep(1000); // give the pipe server a moment to come up
    const std::wstring response = SendPipeRequest("{\"id\":\"apply\",\"type\":\"RestartExplorer\"}");
    if (response.empty()) {
        fwprintf(stderr, L"RestartExplorer IPC failed; restart Explorer manually to apply\n");
        return 1;
    }
    wprintf(L"explorer restart requested: %s\n", response.c_str());
    return 0;
}

// restart-explorer: kill the shell and relaunch it in the user's session.
// From SYSTEM (MSI custom actions) the relaunch goes through the user token;
// from a regular user a detached helper does it.
int CmdRestartExplorer() {
    const DWORD sessionId = WTSGetActiveConsoleSessionId();
    if (sessionId != 0xFFFFFFFF) {
        // Find explorer in the active session and clone its token for relaunch.
        const DWORD explorerPid = FindProcessId(kExplorerName);
        if (explorerPid != 0) {
            const Handle explorerProc(OpenProcess(PROCESS_QUERY_INFORMATION, FALSE, explorerPid));
            HANDLE userToken = nullptr;
            HANDLE primaryToken = nullptr;
            if (explorerProc &&
                OpenProcessToken(explorerProc.Get(), TOKEN_DUPLICATE | TOKEN_ASSIGN_PRIMARY |
                                                    TOKEN_QUERY, &userToken) &&
                DuplicateTokenEx(userToken, MAXIMUM_ALLOWED, nullptr, SecurityImpersonation,
                                 TokenPrimary, &primaryToken)) {
                // Kill the shell first, then start it again as the user.
                const Handle killProc(OpenProcess(PROCESS_TERMINATE, FALSE, explorerPid));
                if (killProc) {
                    TerminateProcess(killProc.Get(), 0);
                }
                Sleep(1500);

                wchar_t systemRoot[MAX_PATH] = {};
                GetEnvironmentVariableW(L"SystemRoot", systemRoot,
                                        static_cast<DWORD>(std::size(systemRoot)));
                std::wstring explorerPath = std::wstring(systemRoot) + L"\\explorer.exe";

                STARTUPINFOW si = {};
                si.cb = sizeof(si);
                si.lpDesktop = const_cast<LPWSTR>(L"winsta0\\default");
                PROCESS_INFORMATION pi = {};
                if (CreateProcessAsUserW(primaryToken, explorerPath.c_str(), explorerPath.data(),
                                         nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
                    CloseHandle(pi.hProcess);
                    CloseHandle(pi.hThread);
                    if (userToken) CloseHandle(userToken);
                    CloseHandle(primaryToken);
                    wprintf(L"explorer restarted in user session\n");
                    return 0;
                }
            }
            if (userToken) CloseHandle(userToken);
            if (primaryToken) CloseHandle(primaryToken);
            // Fall through to the helper if the token path failed.
        }
    }

    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi = {};

    wchar_t cmdPath[MAX_PATH] = {};
    if (GetSystemDirectoryW(cmdPath, static_cast<UINT>(std::size(cmdPath))) == 0) {
        fwprintf(stderr, L"GetSystemDirectoryW failed: %lu\n", GetLastError());
        return 1;
    }
    std::wstring cmdExe = std::wstring(cmdPath) + L"\\cmd.exe";
    std::wstring command =
        L"/c taskkill /f /im explorer.exe & timeout /t 2 /nobreak >nul & start \"\" explorer.exe";

    if (!CreateProcessW(cmdExe.c_str(), command.data(), nullptr, nullptr, FALSE,
                        CREATE_NO_WINDOW | DETACHED_PROCESS, nullptr, nullptr, &si, &pi)) {
        fwprintf(stderr, L"CreateProcessW failed: %lu\n", GetLastError());
        return 1;
    }
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    wprintf(L"explorer restart helper spawned\n");
    return 0;
}

struct WatchState {
    DWORD pid = 0;
    bool loaded = false;
    bool failurePrinted = false;
};

int CmdWatch(const std::wstring& dllPath, bool allowAnyPath) {
    if (!ValidateDllPath(dllPath, allowAnyPath)) {
        return 1;
    }

    FreeConsole();

    const Handle stopEvent = OpenStopEvent(SYNCHRONIZE);
    if (!stopEvent) {
        fwprintf(stderr, L"failed to open stop event: %lu\n", GetLastError());
        return 1;
    }

    WatchState state;
    do {
        const CoreLoadResult result = EnsureCoreLoaded(dllPath);
        if (result.error == ERROR_SUCCESS) {
            if (!state.loaded || state.pid != result.pid) {
                if (result.alreadyLoaded) {
                    wprintf(L"TCMAB.dll is loaded in explorer.exe (pid %lu)\n", result.pid);
                } else {
                    wprintf(L"TCMAB started in explorer.exe (pid %lu)\n", result.pid);
                }
            }
            state = {result.pid, true, false};
        } else if (result.error == ERROR_NOT_FOUND) {
            if (state.pid != 0) {
                wprintf(L"explorer.exe not found; waiting...\n");
            }
            state = {};
        } else {
            if (state.loaded || state.pid != result.pid || !state.failurePrinted) {
                fwprintf(stderr,
                         L"TCMAB load failed in explorer.exe (pid %lu): %lu\n",
                         result.pid, result.error);
            }
            state = {result.pid, false, true};
        }

        const DWORD waitResult = WaitForSingleObject(stopEvent.Get(), kWatchIntervalMs);
        if (waitResult == WAIT_OBJECT_0) {
            break;
        }
        if (waitResult == WAIT_FAILED) {
            fwprintf(stderr, L"WaitForSingleObject failed: %lu\n", GetLastError());
            return 1;
        }
    } while (true);

    return 0;
}

void PrintUsage() {
    wprintf(L"tcmab-loader <command> [dllPath]\n"
            L"  run [dllPath]      inject TCMAB.dll into explorer.exe and start\n"
            L"  watch [dllPath]    keep TCMAB.dll loaded in explorer.exe (set-and-forget)\n"
            L"  apply [dllPath]    run + restart Explorer (applies menu changes at once)\n"
            L"  restart-explorer   restart Explorer without touching the core\n"
            L"  stop [dllPath]     stop watch mode, then stop and unload TCMAB.dll\n"
            L"  status             check whether TCMAB.dll is loaded\n"
            L"  install [dllPath]  register autorun via HKCU Run key\n"
            L"  uninstall          remove autorun registration\n");
}

} // namespace

int wmain(int argc, wchar_t* argv[]) {
    if (argc < 2) {
        PrintUsage();
        return 1;
    }

    const std::wstring command = argv[1];
    const std::wstring dllPath = argc >= 3 ? argv[2] : DefaultDllPath();

    if (command == L"run") {
        const RunCommandArgs args = ParseRunArgs(argc, argv, 1);
        return CmdRun(args.dllPath, args.allowAnyPath);
    }
    if (command == L"watch") {
        const RunCommandArgs args = ParseRunArgs(argc, argv, 1);
        return CmdWatch(args.dllPath, args.allowAnyPath);
    }
    if (command == L"apply") {
        const RunCommandArgs args = ParseRunArgs(argc, argv, 1);
        return CmdApply(args);
    }
    if (command == L"restart-explorer") {
        return CmdRestartExplorer();
    }
    if (command == L"stop") {
        return CmdStop(dllPath);
    }
    if (command == L"status") {
        return CmdStatus();
    }
    if (command == L"install") {
        return CmdInstall(dllPath);
    }
    if (command == L"uninstall") {
        return CmdUninstall();
    }

    PrintUsage();
    return 1;
}
