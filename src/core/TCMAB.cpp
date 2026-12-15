#include "TCMAB.h"

#include "Loader.h"
#include "Logger.h"

#include <windows.h>

#include <atomic>
#include <chrono>
#include <future>
#include <thread>

namespace tcmab {

namespace {

enum class HookState {
    Idle,
    Starting,
    Running,
    Stopping,
    Stopped,
};

Loader g_loader;
std::thread g_workerThread;
std::future<bool> g_initFuture;
std::atomic<bool> g_started{false};
std::atomic<HookState> g_state{HookState::Idle};

// Symbol resolution may download PDBs from the Microsoft Symbol Server on
// first run, which easily exceeds 10 seconds on a cold cache.
constexpr DWORD kStartTimeoutMs = 60000;
constexpr DWORD kStopTimeoutMs = 10000;

void SetHookState(HookState state) {
    g_state.store(state, std::memory_order_release);
}

void WorkerThread(std::promise<bool> initPromise) {
    SetHookState(HookState::Starting);
    const bool ok = g_loader.Run();
    initPromise.set_value(ok);
    SetHookState(ok ? HookState::Running : HookState::Stopped);
}

} // namespace

extern "C" DWORD StartHook() {
    if (g_started.exchange(true)) {
        return ERROR_SUCCESS; // already running
    }

    SetHookState(HookState::Starting);

    std::promise<bool> initPromise;
    g_initFuture = initPromise.get_future();
    g_workerThread = std::thread(WorkerThread, std::move(initPromise));

    if (g_initFuture.wait_for(std::chrono::milliseconds(kStartTimeoutMs)) !=
        std::future_status::ready) {
        Logger::Error(L"StartHook timed out waiting for loader initialization");
        return ERROR_TIMEOUT;
    }

    const bool ok = g_initFuture.get();
    if (!ok) {
        Logger::Error(L"Loader initialization failed");
    }
    return ok ? ERROR_SUCCESS : ERROR_GEN_FAILURE;
}

extern "C" DWORD StopHook() {
    if (!g_started.exchange(false)) {
        return 0;
    }

    SetHookState(HookState::Stopping);
    g_loader.Stop();

    if (!g_workerThread.joinable()) {
        SetHookState(HookState::Stopped);
        return 0;
    }

    const HANDLE threadHandle = g_workerThread.native_handle();
    const DWORD waitResult = WaitForSingleObject(threadHandle, kStopTimeoutMs);
    if (waitResult != WAIT_OBJECT_0) {
        Logger::Error(L"StopHook timed out waiting for loader worker thread");
        return 1;
    }

    g_workerThread.join();
    SetHookState(HookState::Stopped);
    return 0;
}

} // namespace tcmab
