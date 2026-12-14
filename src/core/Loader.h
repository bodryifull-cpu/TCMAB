#pragma once

#include <array>
#include <atomic>
#include <chrono>
#include <optional>
#include <string>

#include "ConfigManager.h"
#include "HookEngine.h"
#include "PipeServer.h"
#include "SymbolResolver.h"
#include "Watchdog.h"

namespace copysab {

inline constexpr const char* kCopySABVersion = "0.1.0";

class Loader {
public:
    bool Run();
    void Stop();

private:
    enum class Module {
        Taskbar,
        StartMenu,
        Explorer,
    };

    struct ModuleState {
        bool enabled = true;
        bool loaded = false;
    };

    void OnPipeMessage(const std::wstring& request, std::wstring& response);

    void HandleGetConfig(const std::string& id, std::string& response);
    void HandleSetConfig(const std::string& id, const std::string& request, std::string& response);
    void HandleGetStatus(const std::string& id, std::string& response);
    void HandleRestartExplorer(const std::string& id, std::string& response);
    void HandleModuleToggle(const std::string& id, const std::string& request, std::string& response);

    void RemoveModules();
    void ToggleModule(Module module, bool enabled);
    static std::string ModuleName(Module module);
    static std::string ModuleStateString(const ModuleState& state);
    static std::optional<Module> ParseModuleName(const std::string& name);

    std::string BuildConfigPayload(const AppConfig& config) const;
    std::string BuildStatusPayload() const;
    std::string BuildErrorResponse(
        const std::string& id,
        const std::string& requestType,
        const std::string& code,
        const std::string& message,
        const std::string& module = {}) const;

    std::atomic<bool> running_ = false;
    PipeServer pipeServer_;
    Watchdog watchdog_;
    HookEngine hookEngine_;
    SymbolResolver symbolResolver_;
    ConfigManager configManager_;
    std::array<ModuleState, 3> modules_{};
    AppConfig currentConfig_;
    std::chrono::steady_clock::time_point startTime_;
    bool started_ = false;
};

} // namespace copysab
