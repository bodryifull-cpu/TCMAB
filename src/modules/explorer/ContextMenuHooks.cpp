#include "ContextMenuHooks.h"

#include <Logger.h>

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace copysab {

namespace {

// CLSID of the Windows 11 modern context menu host. Blocking it with an empty
// InprocServer32 forces the shell to fall back to the classic menu.
constexpr wchar_t kClsidRootPath[] =
    L"Software\\Classes\\CLSID\\{86ca1aa0-34aa-4e8b-a509-50c905bae2a2}";
constexpr wchar_t kInprocServer32Path[] =
    L"Software\\Classes\\CLSID\\{86ca1aa0-34aa-4e8b-a509-50c905bae2a2}\\InprocServer32";

// Second host CLSID that newer Windows 11 builds (26H2+) activate for the
// modern context menu; must be blocked as well.
constexpr wchar_t kClsidRootPath2[] =
    L"Software\\Classes\\CLSID\\{51668040-5e31-4023-bbe3-149163bd80f1}";
constexpr wchar_t kInprocServer32Path2[] =
    L"Software\\Classes\\CLSID\\{51668040-5e31-4023-bbe3-149163bd80f1}\\InprocServer32";

bool BlockClsid(const wchar_t* inprocServer32Path) {
    HKEY key = nullptr;
    LONG result = RegCreateKeyExW(
        HKEY_CURRENT_USER, inprocServer32Path, 0, nullptr,
        REG_OPTION_NON_VOLATILE, KEY_WRITE, nullptr, &key, nullptr);
    if (result != ERROR_SUCCESS) {
        Logger::Error(L"BlockClsid: RegCreateKeyExW failed: {}", result);
        return false;
    }

    // Set the (Default) value to an empty string, which is the documented trick.
    result = RegSetValueExW(key, nullptr, 0, REG_SZ,
                            reinterpret_cast<const BYTE*>(L""), sizeof(wchar_t));
    RegCloseKey(key);

    if (result != ERROR_SUCCESS) {
        Logger::Error(L"BlockClsid: RegSetValueExW failed: {}", result);
        return false;
    }
    return true;
}

bool UnblockClsid(const wchar_t* clsidRootPath) {
    const LONG result = RegDeleteTreeW(HKEY_CURRENT_USER, clsidRootPath);
    if (result != ERROR_SUCCESS && result != ERROR_FILE_NOT_FOUND) {
        Logger::Error(L"UnblockClsid: RegDeleteTreeW failed: {}", result);
        return false;
    }
    return true;
}

bool IsClsidBlocked(const wchar_t* inprocServer32Path) {
    HKEY key = nullptr;
    const LONG result = RegOpenKeyExW(
        HKEY_CURRENT_USER, inprocServer32Path, 0, KEY_READ, &key);
    if (result != ERROR_SUCCESS) {
        return false;
    }

    DWORD type = 0;
    wchar_t buffer[1] = {};
    DWORD size = sizeof(buffer);
    const LONG queryResult = RegQueryValueExW(
        key, nullptr, nullptr, &type,
        reinterpret_cast<BYTE*>(buffer), &size);
    RegCloseKey(key);

    if (queryResult != ERROR_SUCCESS && queryResult != ERROR_MORE_DATA) {
        return false;
    }

    return type == REG_SZ;
}

} // namespace

bool EnableClassicContextMenuViaRegistry(bool* restartRequired) {
    if (!BlockClsid(kInprocServer32Path) || !BlockClsid(kInprocServer32Path2)) {
        return false;
    }

    if (restartRequired) {
        *restartRequired = true;
    }
    return true;
}

bool DisableClassicContextMenuViaRegistry(bool* restartRequired) {
    if (!UnblockClsid(kClsidRootPath) || !UnblockClsid(kClsidRootPath2)) {
        return false;
    }

    if (restartRequired) {
        *restartRequired = true;
    }
    return true;
}

bool IsClassicContextMenuEnabled() {
    return IsClsidBlocked(kInprocServer32Path) && IsClsidBlocked(kInprocServer32Path2);
}

} // namespace copysab
