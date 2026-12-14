#include "UpdateDownloader.h"

#include <windows.h>
#include <bcrypt.h>
#include <winhttp.h>

#include <cctype>
#include <filesystem>
#include <string>
#include <vector>

namespace copysab {

namespace {

constexpr DWORD kTimeoutMs = 5000;
constexpr DWORD kMaxDownloadSize = 100 * 1024 * 1024;
constexpr DWORD kFileChunkSize = 64 * 1024;

std::wstring Widen(const std::string& text) {
    return std::wstring(text.begin(), text.end());
}

bool IsHttpsScheme(const std::wstring& url) {
    if (url.size() < 8) {
        return false;
    }
    return (url[0] == L'h' || url[0] == L'H') &&
           (url[1] == L't' || url[1] == L'T') &&
           (url[2] == L't' || url[2] == L'T') &&
           (url[3] == L'p' || url[3] == L'P') &&
           (url[4] == L's' || url[4] == L'S') &&
           url[5] == L':' && url[6] == L'/' && url[7] == L'/';
}

std::wstring GetTempDownloadPath(const std::wstring& destPath) {
    std::filesystem::path target(destPath);
    std::wstring dir = target.parent_path().wstring();
    if (dir.empty()) {
        dir = L".";
    }
    wchar_t tempPath[MAX_PATH]{};
    if (GetTempFileNameW(dir.c_str(), L"csu", 0, tempPath) != 0) {
        return tempPath;
    }
    return target.wstring() + L".tmp";
}

class WinHttpHandle {
public:
    explicit WinHttpHandle(HINTERNET handle) : handle_(handle) {}
    ~WinHttpHandle() {
        if (handle_) {
            WinHttpCloseHandle(handle_);
        }
    }
    WinHttpHandle(const WinHttpHandle&) = delete;
    WinHttpHandle& operator=(const WinHttpHandle&) = delete;
    WinHttpHandle(WinHttpHandle&& other) noexcept : handle_(other.handle_) {
        other.handle_ = nullptr;
    }
    WinHttpHandle& operator=(WinHttpHandle&& other) noexcept {
        if (this != &other) {
            if (handle_) {
                WinHttpCloseHandle(handle_);
            }
            handle_ = other.handle_;
            other.handle_ = nullptr;
        }
        return *this;
    }
    explicit operator bool() const { return handle_ != nullptr; }
    HINTERNET get() const { return handle_; }

private:
    HINTERNET handle_;
};

class FileHandle {
public:
    explicit FileHandle(HANDLE handle) : handle_(handle) {}
    ~FileHandle() {
        if (handle_ != INVALID_HANDLE_VALUE) {
            CloseHandle(handle_);
        }
    }
    FileHandle(const FileHandle&) = delete;
    FileHandle& operator=(const FileHandle&) = delete;
    FileHandle(FileHandle&& other) noexcept : handle_(other.handle_) {
        other.handle_ = INVALID_HANDLE_VALUE;
    }
    FileHandle& operator=(FileHandle&& other) noexcept {
        if (this != &other) {
            if (handle_ != INVALID_HANDLE_VALUE) {
                CloseHandle(handle_);
            }
            handle_ = other.handle_;
            other.handle_ = INVALID_HANDLE_VALUE;
        }
        return *this;
    }
    explicit operator bool() const { return handle_ != INVALID_HANDLE_VALUE; }
    HANDLE get() const { return handle_; }
    HANDLE release() noexcept {
        const HANDLE handle = handle_;
        handle_ = INVALID_HANDLE_VALUE;
        return handle;
    }

private:
    HANDLE handle_;
};

} // namespace

bool Download(const std::string& url, const std::wstring& destPath) {
    const std::wstring urlW = Widen(url);
    if (!IsHttpsScheme(urlW)) {
        return false;
    }

    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(destPath).parent_path(), ec);
    if (ec) {
        return false;
    }

    URL_COMPONENTS components{};
    components.dwStructSize = sizeof(components);

    wchar_t host[256]{};
    wchar_t path[2048]{};
    components.lpszHostName = host;
    components.dwHostNameLength = static_cast<DWORD>(std::size(host));
    components.lpszUrlPath = path;
    components.dwUrlPathLength = static_cast<DWORD>(std::size(path));

    if (!WinHttpCrackUrl(urlW.c_str(), 0, 0, &components)) {
        return false;
    }

    const WinHttpHandle session(WinHttpOpen(
        L"CopySAB/1.0",
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0));
    if (!session) {
        return false;
    }

    WinHttpSetTimeouts(session.get(), kTimeoutMs, kTimeoutMs, kTimeoutMs, kTimeoutMs);

    const WinHttpHandle connection(WinHttpConnect(session.get(), components.lpszHostName, components.nPort, 0));
    if (!connection) {
        return false;
    }

    const WinHttpHandle request(WinHttpOpenRequest(
        connection.get(),
        L"GET",
        components.lpszUrlPath,
        nullptr,
        WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES,
        WINHTTP_FLAG_SECURE));
    if (!request) {
        return false;
    }

    if (!WinHttpSendRequest(request.get(), WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                            WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(request.get(), nullptr)) {
        return false;
    }

    DWORD statusCode = 0;
    DWORD statusSize = sizeof(statusCode);
    if (!WinHttpQueryHeaders(request.get(),
                             WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             WINHTTP_HEADER_NAME_BY_INDEX,
                             &statusCode,
                             &statusSize,
                             WINHTTP_NO_HEADER_INDEX) ||
        statusCode != HTTP_STATUS_OK) {
        return false;
    }

    const std::wstring tempPath = GetTempDownloadPath(destPath);
    FileHandle file(CreateFileW(
        tempPath.c_str(),
        GENERIC_WRITE,
        0,
        nullptr,
        CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        nullptr));
    if (!file) {
        std::filesystem::remove(tempPath, ec);
        return false;
    }

    DWORD totalSize = 0;
    for (;;) {
        DWORD available = 0;
        if (!WinHttpQueryDataAvailable(request.get(), &available)) {
            std::filesystem::remove(tempPath, ec);
            return false;
        }
        if (available == 0) {
            break;
        }
        if (totalSize + available > kMaxDownloadSize) {
            std::filesystem::remove(tempPath, ec);
            return false;
        }

        std::vector<char> buffer(available);
        DWORD read = 0;
        if (!WinHttpReadData(request.get(), buffer.data(), available, &read)) {
            std::filesystem::remove(tempPath, ec);
            return false;
        }

        DWORD written = 0;
        if (!WriteFile(file.get(), buffer.data(), read, &written, nullptr) || written != read) {
            std::filesystem::remove(tempPath, ec);
            return false;
        }
        totalSize += read;
    }

    FlushFileBuffers(file.get());
    CloseHandle(file.release());

    if (!MoveFileExW(tempPath.c_str(), destPath.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        std::filesystem::remove(tempPath, ec);
        return false;
    }

    return true;
}

bool VerifySha256(const std::wstring& filePath, const std::string& expectedHex) {
    const auto expected = HexDecode(expectedHex);
    if (!expected || expected->size() != 32) {
        return false;
    }

    BCRYPT_ALG_HANDLE algHandle = nullptr;
    if (!BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&algHandle, BCRYPT_SHA256_ALGORITHM, nullptr, 0))) {
        return false;
    }

    DWORD objectLength = 0;
    DWORD resultLength = 0;
    if (!BCRYPT_SUCCESS(BCryptGetProperty(algHandle, BCRYPT_OBJECT_LENGTH,
                                          reinterpret_cast<PUCHAR>(&objectLength),
                                          sizeof(objectLength), &resultLength, 0))) {
        BCryptCloseAlgorithmProvider(algHandle, 0);
        return false;
    }

    DWORD hashLength = 0;
    if (!BCRYPT_SUCCESS(BCryptGetProperty(algHandle, BCRYPT_HASH_LENGTH,
                                          reinterpret_cast<PUCHAR>(&hashLength),
                                          sizeof(hashLength), &resultLength, 0))) {
        BCryptCloseAlgorithmProvider(algHandle, 0);
        return false;
    }

    std::vector<uint8_t> hashObject(objectLength);
    BCRYPT_HASH_HANDLE hashHandle = nullptr;
    if (!BCRYPT_SUCCESS(BCryptCreateHash(algHandle, &hashHandle,
                                         hashObject.data(), objectLength,
                                         nullptr, 0, 0))) {
        BCryptCloseAlgorithmProvider(algHandle, 0);
        return false;
    }

    const FileHandle file(CreateFileW(
        filePath.c_str(),
        GENERIC_READ,
        FILE_SHARE_READ,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr));
    if (!file) {
        BCryptDestroyHash(hashHandle);
        BCryptCloseAlgorithmProvider(algHandle, 0);
        return false;
    }

    std::vector<uint8_t> buffer(kFileChunkSize);
    for (;;) {
        DWORD read = 0;
        if (!ReadFile(file.get(), buffer.data(), static_cast<DWORD>(buffer.size()), &read, nullptr)) {
            BCryptDestroyHash(hashHandle);
            BCryptCloseAlgorithmProvider(algHandle, 0);
            return false;
        }
        if (read == 0) {
            break;
        }
        if (!BCRYPT_SUCCESS(BCryptHashData(hashHandle, buffer.data(), read, 0))) {
            BCryptDestroyHash(hashHandle);
            BCryptCloseAlgorithmProvider(algHandle, 0);
            return false;
        }
    }

    std::vector<uint8_t> hash(hashLength);
    if (!BCRYPT_SUCCESS(BCryptFinishHash(hashHandle, hash.data(), hashLength, 0))) {
        BCryptDestroyHash(hashHandle);
        BCryptCloseAlgorithmProvider(algHandle, 0);
        return false;
    }

    BCryptDestroyHash(hashHandle);
    BCryptCloseAlgorithmProvider(algHandle, 0);

    return hash == *expected;
}

std::string HexEncode(const std::vector<uint8_t>& data) {
    static constexpr char kDigits[] = "0123456789abcdef";
    std::string result;
    result.reserve(data.size() * 2);
    for (const uint8_t byte : data) {
        result += kDigits[byte >> 4];
        result += kDigits[byte & 0x0F];
    }
    return result;
}

std::optional<std::vector<uint8_t>> HexDecode(const std::string& hex) {
    if (hex.size() % 2 != 0) {
        return std::nullopt;
    }
    std::vector<uint8_t> result;
    result.reserve(hex.size() / 2);
    for (size_t i = 0; i < hex.size(); i += 2) {
        const auto high = std::isxdigit(static_cast<unsigned char>(hex[i]));
        const auto low = std::isxdigit(static_cast<unsigned char>(hex[i + 1]));
        if (!high || !low) {
            return std::nullopt;
        }
        const int h = std::isdigit(static_cast<unsigned char>(hex[i]))
                          ? hex[i] - '0'
                          : std::tolower(static_cast<unsigned char>(hex[i])) - 'a' + 10;
        const int l = std::isdigit(static_cast<unsigned char>(hex[i + 1]))
                          ? hex[i + 1] - '0'
                          : std::tolower(static_cast<unsigned char>(hex[i + 1])) - 'a' + 10;
        result.push_back(static_cast<uint8_t>((h << 4) | l));
    }
    return result;
}

} // namespace copysab
