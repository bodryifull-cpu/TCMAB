#pragma once

#include <string>
#include <vector>

namespace copysab {

struct StartMenuItem {
    std::wstring name;
    std::wstring path;
    std::wstring arguments;
    std::wstring iconPath;
    int iconIndex = 0;
};

// Resolves a .lnk shortcut into its target path, arguments, and icon location.
bool ResolveShortcut(const std::wstring& shortcutPath, StartMenuItem& item);

// Returns pinned Start Menu items from the default system locations.
std::vector<StartMenuItem> GetPinnedApps();

// Returns pinned Start Menu items from the supplied search paths.
std::vector<StartMenuItem> GetPinnedApps(const std::vector<std::wstring>& paths);

// Returns recently used applications from the user's FOLDERID_Recent folder.
std::vector<StartMenuItem> GetRecentApps(size_t maxCount = 10);

// Returns recently used applications from the supplied recent-files folder.
std::vector<StartMenuItem> GetRecentApps(const std::wstring& recentPath, size_t maxCount = 10);

} // namespace copysab
