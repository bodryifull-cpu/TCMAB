#pragma once

#include <shared_mutex>
#include <string>

namespace copysab {

struct ModuleConfig {
    bool enabled = true;
};

struct AppConfig {
    ModuleConfig explorer{true};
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
    // Legacy keys (taskbar, start_menu, etc.) are ignored.
    static bool TryParse(const std::string& json, AppConfig& out);

private:
    std::wstring GetConfigPath() const;
    bool EnsureDirectory(const std::wstring& filePath) const;

    std::wstring path_;
    mutable std::shared_mutex mutex_;
};

} // namespace copysab
