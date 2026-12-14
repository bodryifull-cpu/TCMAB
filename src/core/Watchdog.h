#pragma once

#include <atomic>
#include <chrono>
#include <cstddef>
#include <deque>
#include <mutex>
#include <thread>

#include <windows.h>

namespace copysab {

class Watchdog {
public:
    Watchdog();
    ~Watchdog();

    bool Start();
    void Stop();

    // Synchronous restart request from IPC. Subject to the same boot-loop
    // protection as automatic restarts.
    bool RestartExplorerNow();

    // Number of explorer restarts performed since Start().
    size_t GetRestartCount() const;

private:
    void WorkerThread();
    void CheckExplorer();
    bool RestartExplorer();

    HANDLE stopEvent_ = INVALID_HANDLE_VALUE;
    std::thread worker_;
    std::atomic<bool> running_ = false;
    mutable std::mutex restartMutex_;
    std::deque<std::chrono::system_clock::time_point> restartHistory_;
};

} // namespace copysab
