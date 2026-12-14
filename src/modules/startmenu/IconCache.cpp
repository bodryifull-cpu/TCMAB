#include "IconCache.h"

#include <shellapi.h>
#include <shlobj.h>

#include <filesystem>

namespace copysab {

namespace {

HICON LoadIconFromPath(const std::wstring& path, int iconIndex) {
    if (path.starts_with(L"shell:") || path.starts_with(L"::{")) {
        SHFILEINFOW sfi{};
        if (SHGetFileInfoW(path.c_str(), 0, &sfi, sizeof(sfi), SHGFI_ICON | SHGFI_SMALLICON) != 0) {
            return sfi.hIcon;
        }
        return nullptr;
    }

    HICON icon = nullptr;
    const std::wstring extension = std::filesystem::path(path).extension().wstring();
    if (extension == L".exe" || extension == L".dll") {
        ExtractIconExW(path.c_str(), iconIndex, nullptr, &icon, 1);
    }
    if (icon == nullptr) {
        SHFILEINFOW sfi{};
        if (SHGetFileInfoW(path.c_str(), 0, &sfi, sizeof(sfi), SHGFI_ICON | SHGFI_SMALLICON) != 0) {
            icon = sfi.hIcon;
        }
    }
    return icon;
}

} // namespace

IconCache::IconCache() = default;

IconCache::~IconCache() {
    Clear();
}

HICON IconCache::Get(const std::wstring& path, int iconIndex) {
    std::lock_guard lock(m_mutex);
    const std::wstring key = path + L":" + std::to_wstring(iconIndex);
    const auto it = m_cache.find(key);
    if (it != m_cache.end()) {
        return it->second;
    }

    HICON icon = LoadIconFromPath(path, iconIndex);
    if (icon != nullptr) {
        m_cache.emplace(key, icon);
    }
    return icon;
}

void IconCache::Clear() {
    std::lock_guard lock(m_mutex);
    for (const auto& pair : m_cache) {
        DestroyIcon(pair.second);
    }
    m_cache.clear();
}

} // namespace copysab
