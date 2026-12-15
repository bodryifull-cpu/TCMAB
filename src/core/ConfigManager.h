#pragma once

#include <shared_mutex>
#include <string>

namespace copysab {

enum class TaskbarPosition {
    Bottom = 0,
    Top = 1,
    Left = 2,
    Right = 3,
};

struct TaskbarConfig {
    bool combineButtons = false;
    bool showLabels = true;
    TaskbarPosition taskbarPosition = TaskbarPosition::Bottom;
    bool smallButtons = false;
    bool classicTray = false;
};

struct ModuleConfig {
    bool enabled = true;
};

struct AppConfig {
    ModuleConfig taskbar{false};
    ModuleConfig startMenu{false};
    ModuleConfig explorer{true};
    TaskbarConfig taskbarConfig;
};

class ConfigManager {
public:
    ConfigManager();
    explicit ConfigManager(std::wstring path);

    // Load config from disk. If the file is missing, returns defaults and
    // persists a default configuration file.
    AppConfig Load();

    // Persist a validated config to disk.
    void Save(const AppConfig& config);

    // Parse a JSON payload into an AppConfig. Returns true if the JSON is
    // structurally valid; invalid fields fall back to their defaults.
    static bool TryParse(const std::string& json, AppConfig& out);

private:
    std::wstring GetConfigPath() const;
    bool EnsureDirectory(const std::wstring& filePath) const;

    std::wstring path_;
    mutable std::shared_mutex mutex_;
};

} // namespace copysab
