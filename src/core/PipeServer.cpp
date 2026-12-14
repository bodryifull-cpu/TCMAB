#include "PipeServer.h"

#include "Logger.h"

#include <windows.h>
#include <sddl.h>

#include <cctype>
#include <cstring>
#include <vector>

namespace copysab {

namespace {

// Lightweight RAII wrapper for a Windows HANDLE.
class Handle {
public:
    explicit Handle(HANDLE handle = INVALID_HANDLE_VALUE) : handle_(handle) {}
    ~Handle() { Close(); }

    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;

    Handle(Handle&& other) noexcept : handle_(other.handle_) {
        other.handle_ = INVALID_HANDLE_VALUE;
    }

    Handle& operator=(Handle&& other) noexcept {
        if (this != &other) {
            Close();
            handle_ = other.handle_;
            other.handle_ = INVALID_HANDLE_VALUE;
        }
        return *this;
    }

    explicit operator bool() const {
        return handle_ != nullptr && handle_ != INVALID_HANDLE_VALUE;
    }

    HANDLE get() const { return handle_; }

    void Close() {
        if (*this) {
            CloseHandle(handle_);
            handle_ = INVALID_HANDLE_VALUE;
        }
    }

private:
    HANDLE handle_;
};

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

} // namespace

PipeServer::PipeServer() = default;

PipeServer::~PipeServer() {
    Stop();
}

bool PipeServer::Start(const std::wstring& pipeName, PipeHandler handler) {
    if (running_ || pipe_ != INVALID_HANDLE_VALUE) {
        return false;
    }

    pipeName_ = pipeName;
    handler_ = handler;

    PSECURITY_DESCRIPTOR sd = nullptr;
    // Local System and Built-in Administrators retain Generic All. Interactive
    // Users receive only Generic Read/Write so they cannot change the pipe DACL
    // or take ownership.
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(
            L"D:P(A;;GA;;;SY)(A;;GA;;;BA)(A;;GRGW;;;IU)",
            SDDL_REVISION_1,
            &sd,
            nullptr)) {
        Logger::Error(L"PipeServer: SDDL conversion failed, error {}", GetLastError());
        return false;
    }

    SECURITY_ATTRIBUTES sa = {};
    sa.nLength = sizeof(sa);
    sa.lpSecurityDescriptor = sd;
    sa.bInheritHandle = FALSE;

    pipe_ = CreateNamedPipeW(
        pipeName_.c_str(),
        PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED,
        PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT,
        PIPE_UNLIMITED_INSTANCES,
        65536,
        65536,
        0,
        &sa);
    LocalFree(sd);

    if (pipe_ == INVALID_HANDLE_VALUE) {
        Logger::Error(L"PipeServer: CreateNamedPipeW failed, error {}, name='{}' (len {})",
                      GetLastError(), pipeName_, pipeName_.size());
        return false;
    }

    stopEvent_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (stopEvent_ == INVALID_HANDLE_VALUE) {
        Logger::Error(L"PipeServer: CreateEventW failed, error {}", GetLastError());
        CloseHandle(pipe_);
        pipe_ = INVALID_HANDLE_VALUE;
        return false;
    }

    running_ = true;
    worker_ = std::thread(&PipeServer::WorkerThread, this);
    return true;
}

void PipeServer::Stop() {
    running_ = false;
    if (stopEvent_ != INVALID_HANDLE_VALUE) {
        SetEvent(stopEvent_);
    }
    if (worker_.joinable()) {
        worker_.join();
    }
    if (pipe_ != INVALID_HANDLE_VALUE) {
        CloseHandle(pipe_);
        pipe_ = INVALID_HANDLE_VALUE;
    }
    if (stopEvent_ != INVALID_HANDLE_VALUE) {
        CloseHandle(stopEvent_);
        stopEvent_ = INVALID_HANDLE_VALUE;
    }
}

bool PipeServer::ReadAll(std::vector<uint8_t>& buffer, DWORD size) {
    buffer.resize(size);
    DWORD totalRead = 0;
    while (totalRead < size) {
        OVERLAPPED ov = {};
        ov.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        [[maybe_unused]] Handle event(ov.hEvent);

        DWORD read = 0;
        BOOL ok = ReadFile(pipe_, buffer.data() + totalRead, size - totalRead, &read, &ov);
        if (!ok) {
            const DWORD err = GetLastError();
            if (err != ERROR_IO_PENDING) {
                return false;
            }

            HANDLE waits[2] = { stopEvent_, ov.hEvent };
            const DWORD wait = WaitForMultipleObjects(2, waits, FALSE, INFINITE);
            if (wait == WAIT_OBJECT_0) {
                CancelIoEx(pipe_, &ov);
                return false;
            }

            DWORD transferred = 0;
            if (!GetOverlappedResult(pipe_, &ov, &transferred, FALSE)) {
                return false;
            }
            read = transferred;
        }

        totalRead += read;
        if (read == 0) {
            return false;
        }
    }
    return true;
}

bool PipeServer::WriteAll(const std::vector<uint8_t>& buffer) {
    DWORD totalWritten = 0;
    const DWORD size = static_cast<DWORD>(buffer.size());
    while (totalWritten < size) {
        OVERLAPPED ov = {};
        ov.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        [[maybe_unused]] Handle event(ov.hEvent);

        DWORD written = 0;
        BOOL ok = WriteFile(pipe_, buffer.data() + totalWritten, size - totalWritten, &written, &ov);
        if (!ok) {
            const DWORD err = GetLastError();
            if (err != ERROR_IO_PENDING) {
                return false;
            }

            HANDLE waits[2] = { stopEvent_, ov.hEvent };
            const DWORD wait = WaitForMultipleObjects(2, waits, FALSE, INFINITE);
            if (wait == WAIT_OBJECT_0) {
                CancelIoEx(pipe_, &ov);
                return false;
            }

            DWORD transferred = 0;
            if (!GetOverlappedResult(pipe_, &ov, &transferred, FALSE)) {
                return false;
            }
            written = transferred;
        }

        totalWritten += written;
        if (written == 0) {
            return false;
        }
    }
    return true;
}

bool PipeServer::ServeClient() {
    std::vector<uint8_t> lengthBytes;
    if (!ReadAll(lengthBytes, 4)) {
        return false;
    }

    const DWORD length =
        static_cast<DWORD>(lengthBytes[0]) |
        (static_cast<DWORD>(lengthBytes[1]) << 8) |
        (static_cast<DWORD>(lengthBytes[2]) << 16) |
        (static_cast<DWORD>(lengthBytes[3]) << 24);

    if (!IsValidPipeFrameLength(length)) {
        Logger::Error(L"Pipe client sent oversized frame ({} bytes), disconnecting", length);
        return false;
    }

    std::vector<uint8_t> payload;
    if (!ReadAll(payload, length)) {
        return false;
    }

    const std::string requestUtf8(payload.begin(), payload.end());
    const std::wstring request = Utf8ToWide(requestUtf8);
    Logger::Info(L"PipeServer: request received ({} bytes)", payload.size());

    std::wstring response;
    if (handler_) {
        handler_(request, response);
    } else {
        response = L"{\"id\":\"\",\"type\":\"ErrorResponse\",\"success\":false,\"error\":{\"code\":\"INTERNAL_ERROR\",\"message\":\"no handler\"},\"payload\":{}}";
    }

    if (response.empty()) {
        response = L"{\"id\":\"\",\"type\":\"Response\",\"success\":true,\"error\":null,\"payload\":{}}";
    }

    Logger::Info(L"PipeServer: handler returned, responding");
    const std::string responseUtf8 = WideToUtf8(response);
    if (responseUtf8.size() > kMaxPipeFrameSize) {
        Logger::Error(L"Pipe response exceeds maximum frame size");
        return false;
    }

    std::vector<uint8_t> out(4 + responseUtf8.size());
    out[0] = static_cast<uint8_t>(responseUtf8.size());
    out[1] = static_cast<uint8_t>(responseUtf8.size() >> 8);
    out[2] = static_cast<uint8_t>(responseUtf8.size() >> 16);
    out[3] = static_cast<uint8_t>(responseUtf8.size() >> 24);
    std::memcpy(out.data() + 4, responseUtf8.data(), responseUtf8.size());

    const bool written = WriteAll(out);
    Logger::Info(L"PipeServer: WriteAll {} ({} bytes)", written ? L"completed" : L"FAILED", out.size());
    if (written) {
        // Overlapped write completes when data hits the pipe buffer, not when
        // the client reads it. Without this flush, DisconnectNamedPipe would
        // discard the unread response.
        FlushFileBuffers(pipe_);
    }
    return written;
}

void PipeServer::WorkerThread() {
    while (running_) {
        OVERLAPPED ov = {};
        ov.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        [[maybe_unused]] Handle event(ov.hEvent);

        const BOOL connected = ConnectNamedPipe(pipe_, &ov);
        if (!connected) {
            const DWORD err = GetLastError();
            if (err == ERROR_IO_PENDING) {
                HANDLE waits[2] = { stopEvent_, ov.hEvent };
                const DWORD wait = WaitForMultipleObjects(2, waits, FALSE, INFINITE);
                if (wait == WAIT_OBJECT_0) {
                    CancelIoEx(pipe_, &ov);
                    break;
                }

                DWORD transferred = 0;
                if (!GetOverlappedResult(pipe_, &ov, &transferred, FALSE)) {
                    break;
                }
            } else if (err != ERROR_PIPE_CONNECTED) {
                break;
            }
        }

        if (!running_) {
            break;
        }

        ServeClient();
        DisconnectNamedPipe(pipe_);
    }
}

} // namespace copysab
