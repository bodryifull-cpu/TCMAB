#include "Watchdog.h"

#include "Injector.h"
#include "Logger.h"

#include <windows.h>

#include <string>

namespace copysab {

namespace {

constexpr DWORD kCheckIntervalMs = 2000;
constexpr size_t kMaxRestarts = 5;
constexpr DWORD kWindowSeconds = 600;

} // namespace

bool Watchdog::RestartExplorerNow() {
    Logger::Info(L"RestartExplorerNow invoked");
    return RestartExplorer();
}

size_t Watchdog::GetRestartCount() const {
    std::lock_guard<std::mutex> lock(restartMutex_);
    return restartHistory_.size();
}

Watchdog::Watchdog() = default;

Watchdog::~Watchdog() {
    Stop();
}

bool Watchdog::Start() {
    if (running_) {
        return true;
    }

    stopEvent_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (stopEvent_ == INVALID_HANDLE_VALUE) {
        return false;
    }

    restartHistory_.clear();
    running_ = true;
    worker_ = std::thread(&Watchdog::WorkerThread, this);
    return true;
}

void Watchdog::Stop() {
    running_ = false;
    if (stopEvent_ != INVALID_HANDLE_VALUE) {
        SetEvent(stopEvent_);
    }
    if (worker_.joinable()) {
        worker_.join();
    }
    if (stopEvent_ != INVALID_HANDLE_VALUE) {
        CloseHandle(stopEvent_);
        stopEvent_ = INVALID_HANDLE_VALUE;
    }
}

void Watchdog::WorkerThread() {
    Logger::Info(L"Watchdog started");
    while (running_) {
        const DWORD wait = WaitForSingleObject(stopEvent_, kCheckIntervalMs);
        if (wait == WAIT_OBJECT_0) {
            break;
        }
        CheckExplorer();
    }
    Logger::Info(L"Watchdog stopped");
}

void Watchdog::CheckExplorer() {
    const uint32_t pid = Injector::FindExplorerPid();
    if (pid != 0) {
        return;
    }

    Logger::Warn(L"explorer.exe not found, restarting shell");
    RestartExplorer();
}

bool Watchdog::RestartExplorer() {
    const auto now = std::chrono::system_clock::now();

    {
        std::lock_guard<std::mutex> lock(restartMutex_);
        while (!restartHistory_.empty() &&
               (now - restartHistory_.front()) > std::chrono::seconds(kWindowSeconds)) {
            restartHistory_.pop_front();
        }

        if (restartHistory_.size() >= kMaxRestarts) {
            Logger::Error(L"Boot-loop protection triggered: too many explorer restarts");
            running_ = false;
            return false;
        }

        restartHistory_.push_back(now);
    }

    wchar_t systemRoot[MAX_PATH]{};
    GetEnvironmentVariableW(L"SystemRoot", systemRoot, static_cast<DWORD>(std::size(systemRoot)));

    std::wstring explorerPath = systemRoot[0] != L'\0' ? std::wstring(systemRoot) : std::wstring(L"C:\\Windows");
    if (!explorerPath.empty() && explorerPath.back() != L'\\') {
        explorerPath += L'\\';
    }
    explorerPath += L"explorer.exe";

    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi = {};

    const BOOL ok = CreateProcessW(explorerPath.c_str(), nullptr, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi);
    if (ok) {
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        Logger::Info(L"explorer.exe restarted");
        return true;
    }

    Logger::Error(L"Failed to restart explorer.exe");
    return false;
}

} // namespace copysab
