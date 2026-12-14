#pragma once

#include <atomic>
#include <functional>
#include <string>
#include <thread>

#include <windows.h>

namespace copysab {

using PipeHandler = std::function<void(const std::wstring& request, std::wstring& response)>;

// Upper bound for a single pipe frame (length prefix + payload). Frames larger
// than this are rejected to protect the server from unbounded allocations.
constexpr DWORD kMaxPipeFrameSize = 1 * 1024 * 1024;

inline constexpr bool IsValidPipeFrameLength(DWORD length) {
    return length > 0 && length <= kMaxPipeFrameSize;
}

class PipeServer {
public:
    PipeServer();
    ~PipeServer();

    bool Start(const std::wstring& pipeName, PipeHandler handler);
    void Stop();

private:
    void WorkerThread();
    bool ServeClient();
    bool ReadAll(std::vector<uint8_t>& buffer, DWORD size);
    bool WriteAll(const std::vector<uint8_t>& buffer);

    std::wstring pipeName_;
    PipeHandler handler_;
    HANDLE pipe_ = INVALID_HANDLE_VALUE;
    HANDLE stopEvent_ = INVALID_HANDLE_VALUE;
    std::thread worker_;
    std::atomic<bool> running_ = false;
};

} // namespace copysab
