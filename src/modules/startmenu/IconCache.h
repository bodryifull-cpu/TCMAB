#pragma once

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <mutex>
#include <string>
#include <unordered_map>

namespace copysab {

// Thread-safe cache for small HICON handles loaded from executable or shell paths.
class IconCache {
public:
    IconCache();
    ~IconCache();

    IconCache(const IconCache&) = delete;
    IconCache& operator=(const IconCache&) = delete;

    // Returns a cached small icon for the given path, or loads and caches a new one.
    HICON Get(const std::wstring& path, int iconIndex);

    // Destroys all cached icons and clears the cache.
    void Clear();

private:
    std::mutex m_mutex;
    std::unordered_map<std::wstring, HICON> m_cache;
};

} // namespace copysab
