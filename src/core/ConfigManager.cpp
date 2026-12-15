#include "ConfigManager.h"

#include <windows.h>

#include <cctype>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace copysab {

namespace {

constexpr const char* kDefaultConfig = R"({
  "taskbar": {
    "enabled": false,
    "combine_buttons": false,
    "show_labels": true,
    "taskbar_position": 0,
    "small_buttons": false,
    "classic_tray": false
  },
  "start_menu": {
    "enabled": false
  },
  "explorer": {
    "enabled": true
  }
})";

std::wstring GetProgramDataPath() {
    wchar_t buffer[MAX_PATH]{};
    const DWORD len = GetEnvironmentVariableW(L"ProgramData", buffer, static_cast<DWORD>(std::size(buffer)));
    if (len == 0 || len >= std::size(buffer)) {
        return {};
    }
    return std::wstring(buffer) + L"\\CopySAB";
}

std::wstring GetTempConfigPath() {
    wchar_t buffer[MAX_PATH]{};
    DWORD len = GetTempPath2W(static_cast<DWORD>(std::size(buffer)), buffer);
    if (len == 0 || len >= std::size(buffer)) {
        len = GetTempPathW(static_cast<DWORD>(std::size(buffer)), buffer);
        if (len == 0 || len >= std::size(buffer)) {
            return L".\\CopySAB";
        }
    }

    std::wstring path(buffer);
    if (!path.empty() && path.back() != L'\\' && path.back() != L'/') {
        path += L'\\';
    }
    return path + L"CopySAB";
}

std::string ReadFileUtf8(const std::wstring& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return {};
    }
    std::ostringstream ss;
    ss << file.rdbuf();
    return ss.str();
}

bool WriteFileUtf8(const std::wstring& path, const std::string& data) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file) {
        return false;
    }
    file.write(data.data(), static_cast<std::streamsize>(data.size()));
    return file.good();
}

// Locate the object value associated with a top-level key. Returns the content
// inside the matching braces, not including the braces themselves.
std::string ExtractObjectValue(const std::string& json, const std::string& key) {
    const std::string pattern = "\"" + key + "\"";
    size_t pos = json.find(pattern);
    if (pos == std::string::npos) {
        return {};
    }
    pos += pattern.size();
    while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) {
        ++pos;
    }
    if (pos >= json.size() || json[pos] != ':') {
        return {};
    }
    ++pos;
    while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) {
        ++pos;
    }
    if (pos >= json.size() || json[pos] != '{') {
        return {};
    }
    ++pos;

    size_t depth = 1;
    const size_t start = pos;
    while (pos < json.size() && depth > 0) {
        const char c = json[pos];
        if (c == '"') {
            ++pos;
            while (pos < json.size() && json[pos] != '"') {
                if (json[pos] == '\\' && pos + 1 < json.size()) {
                    pos += 2;
                } else {
                    ++pos;
                }
            }
            if (pos < json.size()) {
                ++pos;
            }
            continue;
        }
        if (c == '{') {
            ++depth;
        } else if (c == '}') {
            --depth;
        }
        ++pos;
    }
    if (depth != 0) {
        return {};
    }
    return json.substr(start, pos - start - 1);
}

bool ExtractBoolValue(const std::string& json, const std::string& key, bool defaultValue) {
    const std::string pattern = "\"" + key + "\"";
    size_t pos = json.find(pattern);
    if (pos == std::string::npos) {
        return defaultValue;
    }
    pos += pattern.size();
    while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) {
        ++pos;
    }
    if (pos >= json.size() || json[pos] != ':') {
        return defaultValue;
    }
    ++pos;
    while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) {
        ++pos;
    }
    if (pos + 3 < json.size() && std::strncmp(json.data() + pos, "true", 4) == 0 &&
        (pos + 4 >= json.size() || !std::isalnum(static_cast<unsigned char>(json[pos + 4])))) {
        return true;
    }
    if (pos + 4 < json.size() && std::strncmp(json.data() + pos, "false", 5) == 0 &&
        (pos + 5 >= json.size() || !std::isalnum(static_cast<unsigned char>(json[pos + 5])))) {
        return false;
    }
    return defaultValue;
}

int ExtractIntValue(const std::string& json, const std::string& key, int defaultValue) {
    const std::string pattern = "\"" + key + "\"";
    size_t pos = json.find(pattern);
    if (pos == std::string::npos) {
        return defaultValue;
    }
    pos += pattern.size();
    while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) {
        ++pos;
    }
    if (pos >= json.size() || json[pos] != ':') {
        return defaultValue;
    }
    ++pos;
    while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) {
        ++pos;
    }

    const bool negative = pos < json.size() && json[pos] == '-';
    if (negative) {
        ++pos;
    }

    int value = 0;
    bool hasDigit = false;
    while (pos < json.size() && std::isdigit(static_cast<unsigned char>(json[pos]))) {
        hasDigit = true;
        value = value * 10 + (json[pos] - '0');
        ++pos;
    }
    if (!hasDigit) {
        return defaultValue;
    }
    return negative ? -value : value;
}

std::string BoolToString(bool value) {
    return value ? "true" : "false";
}

std::string ConfigToJson(const AppConfig& config) {
    std::string json = "{\n";
    json += "  \"taskbar\": {\n";
    json += "    \"enabled\": " + BoolToString(config.taskbar.enabled) + ",\n";
    json += "    \"combine_buttons\": " + BoolToString(config.taskbarConfig.combineButtons) + ",\n";
    json += "    \"show_labels\": " + BoolToString(config.taskbarConfig.showLabels) + ",\n";
    json += "    \"taskbar_position\": " + std::to_string(static_cast<int>(config.taskbarConfig.taskbarPosition)) + ",\n";
    json += "    \"small_buttons\": " + BoolToString(config.taskbarConfig.smallButtons) + ",\n";
    json += "    \"classic_tray\": " + BoolToString(config.taskbarConfig.classicTray) + "\n";
    json += "  },\n";
    json += "  \"start_menu\": {\n";
    json += "    \"enabled\": " + BoolToString(config.startMenu.enabled) + "\n";
    json += "  },\n";
    json += "  \"explorer\": {\n";
    json += "    \"enabled\": " + BoolToString(config.explorer.enabled) + "\n";
    json += "  }\n";
    json += "}\n";
    return json;
}

} // namespace

ConfigManager::ConfigManager() = default;

ConfigManager::ConfigManager(std::wstring path) : path_(std::move(path)) {}

AppConfig ConfigManager::Load() {
    std::shared_lock lock(mutex_);

    const std::wstring configPath = GetConfigPath();
    if (configPath.empty()) {
        return AppConfig{};
    }

    if (!std::filesystem::exists(configPath)) {
        lock.unlock();
        AppConfig defaults;
        Save(defaults);
        return defaults;
    }

    const std::string content = ReadFileUtf8(configPath);
    AppConfig config;
    if (!content.empty() && TryParse(content, config)) {
        return config;
    }
    return AppConfig{};
}

void ConfigManager::Save(const AppConfig& config) {
    std::unique_lock lock(mutex_);

    const std::wstring configPath = GetConfigPath();
    if (configPath.empty() || !EnsureDirectory(configPath)) {
        return;
    }

    WriteFileUtf8(configPath, ConfigToJson(config));
}

bool ConfigManager::TryParse(const std::string& json, AppConfig& out) {
    out = AppConfig{};

    const std::string taskbar = ExtractObjectValue(json, "taskbar");
    out.taskbar.enabled = ExtractBoolValue(taskbar, "enabled", false);
    out.taskbarConfig.combineButtons = ExtractBoolValue(taskbar, "combine_buttons", false);
    out.taskbarConfig.showLabels = ExtractBoolValue(taskbar, "show_labels", true);

    const int position = ExtractIntValue(taskbar, "taskbar_position", 0);
    if (position >= static_cast<int>(TaskbarPosition::Bottom) &&
        position <= static_cast<int>(TaskbarPosition::Right)) {
        out.taskbarConfig.taskbarPosition = static_cast<TaskbarPosition>(position);
    }

    out.taskbarConfig.smallButtons = ExtractBoolValue(taskbar, "small_buttons", false);
    out.taskbarConfig.classicTray = ExtractBoolValue(taskbar, "classic_tray", false);

    const std::string startMenu = ExtractObjectValue(json, "start_menu");
    out.startMenu.enabled = ExtractBoolValue(startMenu, "enabled", false);

    const std::string explorer = ExtractObjectValue(json, "explorer");
    out.explorer.enabled = ExtractBoolValue(explorer, "enabled", true);

    return true;
}

std::wstring ConfigManager::GetConfigPath() const {
    if (!path_.empty()) {
        return path_;
    }

    std::error_code ec;
    std::wstring primary = GetProgramDataPath();
    if (!primary.empty()) {
        std::filesystem::create_directories(primary, ec);
        if (!ec) {
            return primary + L"\\config.json";
        }
    }

    std::wstring fallback = GetTempConfigPath();
    std::filesystem::create_directories(fallback, ec);
    if (!ec) {
        return fallback + L"\\config.json";
    }

    return {};
}

bool ConfigManager::EnsureDirectory(const std::wstring& filePath) const {
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(filePath).parent_path(), ec);
    return !ec;
}

} // namespace copysab
