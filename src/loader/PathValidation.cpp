#include "PathValidation.h"

#include <windows.h>

#include <cwctype>

namespace copysab {

namespace {

std::wstring NormalizePath(const std::wstring& path) {
    if (path.empty()) {
        return {};
    }

    wchar_t buffer[MAX_PATH] = {};
    const DWORD len = GetFullPathNameW(path.c_str(), MAX_PATH, buffer, nullptr);
    if (len == 0 || len >= MAX_PATH) {
        return {};
    }
    return std::wstring(buffer, len);
}

std::wstring ToLower(const std::wstring& text) {
    std::wstring out;
    out.reserve(text.size());
    for (const wchar_t c : text) {
        out += static_cast<wchar_t>(std::towlower(static_cast<wint_t>(c)));
    }
    return out;
}

} // namespace

bool IsTrustedDllPath(const std::wstring& path,
                      const std::vector<std::wstring>& trustedDirs) {
    const std::wstring normalizedPath = NormalizePath(path);
    if (normalizedPath.empty()) {
        return false;
    }

    const std::wstring lowerPath = ToLower(normalizedPath);

    for (const std::wstring& dir : trustedDirs) {
        const std::wstring normalizedDir = NormalizePath(dir);
        if (normalizedDir.empty()) {
            continue;
        }

        std::wstring lowerDir = ToLower(normalizedDir);
        if (lowerDir.back() != L'\\') {
            lowerDir += L'\\';
        }

        if (lowerPath.size() < lowerDir.size()) {
            continue;
        }

        if (_wcsnicmp(lowerPath.c_str(), lowerDir.c_str(), lowerDir.size()) == 0) {
            return true;
        }
    }

    return false;
}

std::vector<std::wstring> GetTrustedDllDirectories() {
    std::vector<std::wstring> dirs;

    wchar_t exePath[MAX_PATH] = {};
    const DWORD exeLen = GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    if (exeLen > 0 && exeLen < MAX_PATH) {
        std::wstring exeDir(exePath);
        const size_t slash = exeDir.find_last_of(L"\\/");
        if (slash != std::wstring::npos) {
            dirs.push_back(exeDir.substr(0, slash));
        }
    }

    wchar_t programFiles[MAX_PATH] = {};
    const DWORD pfLen =
        GetEnvironmentVariableW(L"ProgramFiles", programFiles, MAX_PATH);
    if (pfLen > 0 && pfLen < MAX_PATH) {
        std::wstring copySabDir(programFiles);
        if (!copySabDir.empty() && copySabDir.back() != L'\\') {
            copySabDir += L'\\';
        }
        copySabDir += L"CopySAB";
        dirs.push_back(copySabDir);
    }

    return dirs;
}

} // namespace copysab
