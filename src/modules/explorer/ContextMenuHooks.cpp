#include "ContextMenuHooks.h"

#include <Logger.h>

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace copysab {

namespace {

constexpr wchar_t kClsidRootPath[] =
    L"Software\\Classes\\CLSID\\{86ca1aa0-34aa-4e8b-a509-50c905bae2a2}";
constexpr wchar_t kInprocServer32Path[] =
    L"Software\\Classes\\CLSID\\{86ca1aa0-34aa-4e8b-a509-50c905bae2a2}\\InprocServer32";

} // namespace

bool EnableClassicContextMenuViaRegistry(bool* restartRequired) {
    HKEY key = nullptr;
    LONG result = RegCreateKeyExW(
        HKEY_CURRENT_USER, kInprocServer32Path, 0, nullptr,
        REG_OPTION_NON_VOLATILE, KEY_WRITE, nullptr, &key, nullptr);
    if (result != ERROR_SUCCESS) {
        Logger::Error(L"EnableClassicContextMenuViaRegistry: RegCreateKeyExW failed: {}", result);
        return false;
    }

    // Set the (Default) value to an empty string, which is the documented trick.
    result = RegSetValueExW(key, nullptr, 0, REG_SZ,
                            reinterpret_cast<const BYTE*>(L""), sizeof(wchar_t));
    RegCloseKey(key);

    if (result != ERROR_SUCCESS) {
        Logger::Error(L"EnableClassicContextMenuViaRegistry: RegSetValueExW failed: {}", result);
        return false;
    }

    if (restartRequired) {
        *restartRequired = true;
    }
    return true;
}

bool DisableClassicContextMenuViaRegistry(bool* restartRequired) {
    const LONG result = RegDeleteTreeW(HKEY_CURRENT_USER, kClsidRootPath);
    if (result != ERROR_SUCCESS && result != ERROR_FILE_NOT_FOUND) {
        Logger::Error(L"DisableClassicContextMenuViaRegistry: RegDeleteTreeW failed: {}", result);
        return false;
    }

    if (restartRequired) {
        *restartRequired = true;
    }
    return true;
}

bool IsClassicContextMenuEnabled() {
    HKEY key = nullptr;
    const LONG result = RegOpenKeyExW(
        HKEY_CURRENT_USER, kInprocServer32Path, 0, KEY_READ, &key);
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

} // namespace copysab
