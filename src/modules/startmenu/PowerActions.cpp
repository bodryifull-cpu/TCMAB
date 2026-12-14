#include "PowerActions.h"

#include "Logger.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <powrprof.h>

namespace copysab {

bool EnableShutdownPrivilege() {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &token)) {
        Logger::Error(L"EnableShutdownPrivilege: OpenProcessToken failed: {}", GetLastError());
        return false;
    }

    TOKEN_PRIVILEGES privileges{};
    privileges.PrivilegeCount = 1;
    privileges.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;

    if (!LookupPrivilegeValueW(nullptr, SE_SHUTDOWN_NAME, &privileges.Privileges[0].Luid)) {
        Logger::Error(L"EnableShutdownPrivilege: LookupPrivilegeValue failed: {}", GetLastError());
        CloseHandle(token);
        return false;
    }

    const bool ok = AdjustTokenPrivileges(token, FALSE, &privileges, sizeof(privileges), nullptr, nullptr) != FALSE;
    const DWORD error = GetLastError();
    CloseHandle(token);

    if (!ok || error != ERROR_SUCCESS) {
        Logger::Error(L"EnableShutdownPrivilege: AdjustTokenPrivileges failed: {}", error);
        return false;
    }

    return true;
}

bool LockWorkstation_() {
    if (::LockWorkStation() == FALSE) {
        Logger::Error(L"LockWorkstation_: LockWorkStation failed: {}", GetLastError());
        return false;
    }
    return true;
}

bool LogOff() {
    if (::ExitWindowsEx(EWX_LOGOFF, 0) == FALSE) {
        Logger::Error(L"LogOff: ExitWindowsEx(EWX_LOGOFF) failed: {}", GetLastError());
        return false;
    }
    return true;
}

bool Sleep() {
    if (::SetSuspendState(FALSE, TRUE, FALSE) == FALSE) {
        Logger::Error(L"Sleep: SetSuspendState failed: {}", GetLastError());
        return false;
    }
    return true;
}

bool Shutdown(bool restart) {
    UINT flags = EWX_FORCEIFHUNG;
    flags |= restart ? EWX_REBOOT : EWX_SHUTDOWN;

    if (::ExitWindowsEx(flags, 0) == FALSE) {
        Logger::Error(L"Shutdown: ExitWindowsEx failed: {}", GetLastError());
        return false;
    }
    return true;
}

} // namespace copysab
