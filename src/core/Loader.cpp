#include "Loader.h"

#include "Logger.h"
#include "StartMenuModule.h"
#include "SymbolResolver.h"
#include "TaskbarModule.h"
#include "ExplorerModule.h"

#include <windows.h>

#include <cctype>
#include <cstdint>
#include <cstring>
#include <cwctype>
#include <optional>
#include <string>

namespace copysab {

namespace {

constexpr wchar_t kPipeName[] = L"\\\\.\\pipe\\CopySAB_v1";

std::string WideToUtf8(const std::wstring& wide) {
    if (wide.empty()) {
        return {};
    }
    const int len = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    if (len <= 0) {
        return {};
    }
    std::string utf8(static_cast<size_t>(len), '\0');
    WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide.data(), static_cast<int>(wide.size()), utf8.data(), len, nullptr, nullptr);
    return utf8;
}

std::wstring Utf8ToWide(const std::string& utf8) {
    if (utf8.empty()) {
        return {};
    }
    const int len = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (len <= 0) {
        return {};
    }
    std::wstring wide(static_cast<size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(), static_cast<int>(utf8.size()), wide.data(), len);
    return wide;
}

std::string ExtractStringField(const std::string& json, const std::string& key) {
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
    if (pos >= json.size() || json[pos] != '"') {
        return {};
    }
    ++pos;

    std::string value;
    while (pos < json.size() && json[pos] != '"') {
        if (json[pos] == '\\' && pos + 1 < json.size()) {
            value += json[pos + 1];
            pos += 2;
        } else {
            value += json[pos];
            ++pos;
        }
    }
    return value;
}

std::optional<bool> ExtractBoolField(const std::string& json, const std::string& key) {
    const std::string pattern = "\"" + key + "\"";
    size_t pos = json.find(pattern);
    if (pos == std::string::npos) {
        return std::nullopt;
    }
    pos += pattern.size();
    while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) {
        ++pos;
    }
    if (pos >= json.size() || json[pos] != ':') {
        return std::nullopt;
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
    return std::nullopt;
}

// Locate the object value associated with a key. Returns the content inside
// the matching braces, not including the braces themselves.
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

std::string BoolToString(bool value) {
    return value ? "true" : "false";
}

std::string EscapeString(const std::string& value) {
    std::string out;
    out.reserve(value.size());
    for (const char c : value) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\b': out += "\\b"; break;
        case '\f': out += "\\f"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default: out += c; break;
        }
    }
    return out;
}

std::string BuildSuccessResponse(const std::string& id, const std::string& responseType, const std::string& payload) {
    return "{\"id\":\"" + EscapeString(id) + "\",\"type\":\"" + EscapeString(responseType) +
           "\",\"success\":true,\"error\":null,\"payload\":" + payload + "}";
}

std::string GetWindowsBuildString() {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", 0, KEY_READ, &key) != ERROR_SUCCESS) {
        return "unknown";
    }

    wchar_t buildNumber[32]{};
    DWORD buildSize = static_cast<DWORD>(std::size(buildNumber) * sizeof(wchar_t));
    const DWORD buildType = RegQueryValueExW(key, L"CurrentBuild", nullptr, nullptr, reinterpret_cast<LPBYTE>(buildNumber), &buildSize);

    DWORD ubr = 0;
    DWORD ubrSize = sizeof(ubr);
    const DWORD ubrType = RegQueryValueExW(key, L"UBR", nullptr, nullptr, reinterpret_cast<LPBYTE>(&ubr), &ubrSize);

    RegCloseKey(key);

    if (buildType != ERROR_SUCCESS) {
        return "unknown";
    }

    std::string result;
    const int buildLen = WideCharToMultiByte(CP_UTF8, 0, buildNumber, -1, nullptr, 0, nullptr, nullptr);
    if (buildLen > 1) {
        result.resize(static_cast<size_t>(buildLen));
        WideCharToMultiByte(CP_UTF8, 0, buildNumber, -1, result.data(), buildLen, nullptr, nullptr);
        result.resize(static_cast<size_t>(buildLen - 1));
    } else {
        result = "unknown";
    }

    if (ubrType == ERROR_SUCCESS) {
        result += "." + std::to_string(ubr);
    }
    return result;
}

TaskbarSettings ToModuleTaskbarSettings(const TaskbarConfig& config) {
    TaskbarSettings settings;
    settings.combineButtons = config.combineButtons;
    settings.showLabels = config.showLabels;
    settings.taskbarPosition = static_cast<int>(config.taskbarPosition);
    settings.smallButtons = config.smallButtons;
    settings.classicTray = config.classicTray;
    return settings;
}

StartMenuSettings ToModuleStartMenuSettings(const ModuleConfig& config) {
    StartMenuSettings settings;
    settings.enabled = config.enabled;
    settings.maxRecentItems = 10;
    settings.interceptWinKey = true;
    return settings;
}

ExplorerSettings DefaultExplorerSettings() {
    return ExplorerSettings{};
}

} // namespace

bool Loader::Run() {
    if (running_) {
        return true;
    }

    running_ = true;
    startTime_ = std::chrono::steady_clock::now();

    Logger::Init();
    Logger::Info(L"CopySAB loader starting");

    if (!pipeServer_.Start(kPipeName, [this](const std::wstring& req, std::wstring& resp) {
            OnPipeMessage(req, resp);
        })) {
        Logger::Error(L"Failed to start pipe server");
        running_ = false;
        return false;
    }

    if (!watchdog_.Start()) {
        Logger::Error(L"Failed to start watchdog");
        pipeServer_.Stop();
        running_ = false;
        return false;
    }

    currentConfig_ = configManager_.Load();
    for (size_t i = 0; i < modules_.size(); ++i) {
        modules_[i].enabled = (i == 0 ? currentConfig_.taskbar.enabled :
                               i == 1 ? currentConfig_.startMenu.enabled :
                               currentConfig_.explorer.enabled);
    }

    if (modules_[static_cast<size_t>(Module::Taskbar)].enabled) {
        if (InitializeTaskbarModule(hookEngine_, symbolResolver_, ToModuleTaskbarSettings(currentConfig_.taskbarConfig))) {
            modules_[static_cast<size_t>(Module::Taskbar)].loaded = true;
        }
    }

    if (modules_[static_cast<size_t>(Module::StartMenu)].enabled) {
        if (InitializeStartMenuModule(hookEngine_, symbolResolver_, ToModuleStartMenuSettings(currentConfig_.startMenu))) {
            modules_[static_cast<size_t>(Module::StartMenu)].loaded = true;
        }
    }

    if (modules_[static_cast<size_t>(Module::Explorer)].enabled) {
        if (InitializeExplorerModule(hookEngine_, symbolResolver_, DefaultExplorerSettings())) {
            modules_[static_cast<size_t>(Module::Explorer)].loaded = true;
        }
    }

    ApplyTaskbarSettings(ToModuleTaskbarSettings(currentConfig_.taskbarConfig));
    ApplyStartMenuSettings(hookEngine_, ToModuleStartMenuSettings(currentConfig_.startMenu));

    started_ = true;
    Logger::Info(L"CopySAB loader started");
    return true;
}

void Loader::Stop() {
    if (!running_) {
        return;
    }
    running_ = false;

    Logger::Info(L"CopySAB loader stopping");
    RemoveModules();
    watchdog_.Stop();
    pipeServer_.Stop();
    Logger::Flush();
}

void Loader::RemoveModules() {
    Logger::Info(L"Removing modules");
    if (modules_[static_cast<size_t>(Module::Taskbar)].loaded) {
        ShutdownTaskbarModule(hookEngine_);
    }
    if (modules_[static_cast<size_t>(Module::StartMenu)].loaded) {
        ShutdownStartMenuModule(hookEngine_);
    }
    if (modules_[static_cast<size_t>(Module::Explorer)].loaded) {
        ShutdownExplorerModule(hookEngine_);
    }
    for (ModuleState& state : modules_) {
        state.loaded = false;
    }
    hookEngine_.RemoveAll();
}

void Loader::OnPipeMessage(const std::wstring& requestWide, std::wstring& responseWide) {
    const std::string request = WideToUtf8(requestWide);
    const std::string id = ExtractStringField(request, "id");
    const std::string type = ExtractStringField(request, "type");

    if (type.empty()) {
        responseWide = Utf8ToWide(BuildErrorResponse(id, "ErrorResponse", "INVALID_REQUEST", "missing or invalid type"));
        return;
    }

    std::string response;
    if (type == "GetConfig") {
        HandleGetConfig(id, response);
    } else if (type == "SetConfig") {
        HandleSetConfig(id, request, response);
    } else if (type == "GetStatus") {
        HandleGetStatus(id, response);
    } else if (type == "RestartExplorer") {
        HandleRestartExplorer(id, response);
    } else if (type == "ModuleToggle") {
        HandleModuleToggle(id, request, response);
    } else {
        response = BuildErrorResponse(id, type + "Response", "INVALID_REQUEST", "unknown request type");
    }

    responseWide = Utf8ToWide(response);
}

void Loader::HandleGetConfig(const std::string& id, std::string& response) {
    const AppConfig config = configManager_.Load();
    response = BuildSuccessResponse(id, "GetConfigResponse", BuildConfigPayload(config));
}

void Loader::HandleSetConfig(const std::string& id, const std::string& request, std::string& response) {
    const std::string configJson = ExtractObjectValue(request, "config");
    if (configJson.empty()) {
        response = BuildErrorResponse(id, "SetConfigResponse", "INVALID_REQUEST", "missing config payload");
        return;
    }

    AppConfig config;
    if (!ConfigManager::TryParse("{" + configJson + "}", config)) {
        response = BuildErrorResponse(id, "SetConfigResponse", "VALIDATION_ERROR", "invalid configuration JSON");
        return;
    }

    const int position = static_cast<int>(config.taskbarConfig.taskbarPosition);
    if (position < static_cast<int>(TaskbarPosition::Bottom) || position > static_cast<int>(TaskbarPosition::Right)) {
        response = BuildErrorResponse(id, "SetConfigResponse", "VALIDATION_ERROR", "taskbar_position out of range");
        return;
    }

    configManager_.Save(config);
    currentConfig_ = config;

    for (size_t i = 0; i < modules_.size(); ++i) {
        modules_[i].enabled = (i == 0 ? config.taskbar.enabled :
                               i == 1 ? config.startMenu.enabled :
                               config.explorer.enabled);
    }

    ApplyTaskbarSettings(ToModuleTaskbarSettings(config.taskbarConfig));
    ApplyStartMenuSettings(hookEngine_, ToModuleStartMenuSettings(config.startMenu));
    modules_[static_cast<size_t>(Module::StartMenu)].loaded =
        config.startMenu.enabled && IsStartMenuModuleActive();

    std::string applied = "[";
    bool first = true;
    auto append = [&](const std::string& name, bool enabled) {
        if (!enabled) {
            return;
        }
        if (!first) {
            applied += ",";
        }
        applied += "\"" + name + "\"";
        first = false;
    };
    append("taskbar", modules_[static_cast<size_t>(Module::Taskbar)].enabled);
    append("startMenu", modules_[static_cast<size_t>(Module::StartMenu)].enabled);
    append("explorer", modules_[static_cast<size_t>(Module::Explorer)].enabled);
    applied += "]";

    const std::string payload = "{\"appliedModules\":" + applied + ",\"rejectedKeys\":[]}";
    response = BuildSuccessResponse(id, "SetConfigResponse", payload);
}

void Loader::HandleGetStatus(const std::string& id, std::string& response) {
    response = BuildSuccessResponse(id, "GetStatusResponse", BuildStatusPayload());
}

void Loader::HandleRestartExplorer(const std::string& id, std::string& response) {
    Logger::Info(L"RestartExplorer requested via IPC");
    if (watchdog_.RestartExplorerNow()) {
        const std::string payload = "{\"restarted\":true}";
        response = BuildSuccessResponse(id, "RestartExplorerResponse", payload);
    } else {
        response = BuildErrorResponse(id, "RestartExplorerResponse", "INTERNAL_ERROR", "failed to restart explorer");
    }
}

void Loader::HandleModuleToggle(const std::string& id, const std::string& request, std::string& response) {
    const std::string moduleName = ExtractStringField(request, "module");
    const std::optional<bool> enabled = ExtractBoolField(request, "enabled");

    if (moduleName.empty() || !enabled.has_value()) {
        response = BuildErrorResponse(id, "ModuleToggleResponse", "INVALID_REQUEST", "missing module or enabled");
        return;
    }

    const std::optional<Module> module = ParseModuleName(moduleName);
    if (!module.has_value()) {
        response = BuildErrorResponse(id, "ModuleToggleResponse", "MODULE_NOT_FOUND", "module not found", moduleName);
        return;
    }

    ToggleModule(module.value(), enabled.value());

    const ModuleState& state = modules_[static_cast<size_t>(module.value())];
    const std::string stateName = ModuleStateString(state);
    const std::string payload =
        "{\"module\":\"" + EscapeString(moduleName) +
        "\",\"enabled\":" + BoolToString(state.enabled) +
        ",\"state\":\"" + stateName + "\"}";
    response = BuildSuccessResponse(id, "ModuleToggleResponse", payload);
}

void Loader::ToggleModule(Module module, bool enabled) {
    const size_t index = static_cast<size_t>(module);
    ModuleState& state = modules_[index];
    if (state.enabled == enabled && state.loaded == enabled) {
        state.enabled = enabled;
        return;
    }

    state.enabled = enabled;
    if (enabled && !state.loaded) {
        switch (module) {
        case Module::Taskbar:
            if (InitializeTaskbarModule(hookEngine_, symbolResolver_, ToModuleTaskbarSettings(currentConfig_.taskbarConfig))) {
                state.loaded = true;
            }
            break;
        case Module::StartMenu:
            if (InitializeStartMenuModule(hookEngine_, symbolResolver_, ToModuleStartMenuSettings(currentConfig_.startMenu))) {
                state.loaded = true;
            }
            break;
        case Module::Explorer:
            if (InitializeExplorerModule(hookEngine_, symbolResolver_, DefaultExplorerSettings())) {
                state.loaded = true;
            }
            break;
        }
    } else if (!enabled && state.loaded) {
        switch (module) {
        case Module::Taskbar:
            ShutdownTaskbarModule(hookEngine_);
            break;
        case Module::StartMenu:
            ShutdownStartMenuModule(hookEngine_);
            break;
        case Module::Explorer:
            ShutdownExplorerModule(hookEngine_);
            break;
        }
        state.loaded = false;
    }
}

std::string Loader::ModuleName(Module module) {
    switch (module) {
    case Module::Taskbar:
        return "taskbar";
    case Module::StartMenu:
        return "startMenu";
    case Module::Explorer:
        return "explorer";
    }
    return {};
}

std::string Loader::ModuleStateString(const ModuleState& state) {
    if (state.enabled && state.loaded) {
        return "active";
    }
    if (state.enabled && !state.loaded) {
        return "initializing";
    }
    return "disabled";
}

std::optional<Loader::Module> Loader::ParseModuleName(const std::string& name) {
    if (name == "taskbar") {
        return Module::Taskbar;
    }
    if (name == "startMenu" || name == "start_menu") {
        return Module::StartMenu;
    }
    if (name == "explorer") {
        return Module::Explorer;
    }
    return std::nullopt;
}

std::string Loader::BuildConfigPayload(const AppConfig& config) const {
    std::string payload = "{\"config\":{";
    payload += "\"taskbar\":{";
    payload += "\"enabled\":" + BoolToString(config.taskbar.enabled) + ",";
    payload += "\"combine_buttons\":" + BoolToString(config.taskbarConfig.combineButtons) + ",";
    payload += "\"show_labels\":" + BoolToString(config.taskbarConfig.showLabels) + ",";
    payload += "\"taskbar_position\":" + std::to_string(static_cast<int>(config.taskbarConfig.taskbarPosition)) + ",";
    payload += "\"small_buttons\":" + BoolToString(config.taskbarConfig.smallButtons) + ",";
    payload += "\"classic_tray\":" + BoolToString(config.taskbarConfig.classicTray);
    payload += "},";
    payload += "\"start_menu\":{";
    payload += "\"enabled\":" + BoolToString(config.startMenu.enabled);
    payload += "},";
    payload += "\"explorer\":{";
    payload += "\"enabled\":" + BoolToString(config.explorer.enabled);
    payload += "}";
    payload += "}}";
    return payload;
}

std::string Loader::BuildStatusPayload() const {
    int64_t uptimeSeconds = 0;
    if (started_) {
        uptimeSeconds = std::chrono::duration_cast<std::chrono::seconds>(
                            std::chrono::steady_clock::now() - startTime_)
                            .count();
    }

    std::string payload = "{";
    payload += "\"coreVersion\":\"" + std::string(kCopySABVersion) + "\",";
    payload += "\"windowsBuild\":\"" + EscapeString(GetWindowsBuildString()) + "\",";
    payload += "\"uptimeSeconds\":" + std::to_string(uptimeSeconds) + ",";
    payload += "\"watchdogRestarts\":" + std::to_string(watchdog_.GetRestartCount()) + ",";
    payload += "\"modules\":{";

    auto appendModule = [&](Module module, const ModuleState& state, bool last) {
        const std::string name = ModuleName(module);
        const std::string stateName = ModuleStateString(state);
        payload += "\"" + name + "\":{";
        payload += "\"enabled\":" + BoolToString(state.enabled) + ",";
        payload += "\"state\":\"" + stateName + "\"";
        payload += "}";
        if (!last) {
            payload += ",";
        }
    };

    appendModule(Module::Taskbar, modules_[static_cast<size_t>(Module::Taskbar)], false);
    appendModule(Module::StartMenu, modules_[static_cast<size_t>(Module::StartMenu)], false);
    appendModule(Module::Explorer, modules_[static_cast<size_t>(Module::Explorer)], true);

    payload += "}}";
    return payload;
}

std::string Loader::BuildErrorResponse(
    const std::string& id,
    const std::string& requestType,
    const std::string& code,
    const std::string& message,
    const std::string& module) const {
    std::string error = "{\"code\":\"" + EscapeString(code) + "\",\"message\":\"" + EscapeString(message) + "\"";
    if (!module.empty()) {
        error += ",\"module\":\"" + EscapeString(module) + "\"";
    }
    error += "}";
    return "{\"id\":\"" + EscapeString(id) + "\",\"type\":\"" + EscapeString(requestType) +
           "\",\"success\":false,\"error\":" + error + ",\"payload\":{}}";
}

} // namespace copysab
