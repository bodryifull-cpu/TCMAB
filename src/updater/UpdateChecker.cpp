#include "UpdateChecker.h"

#include "VersionCompare.h"

#include <windows.h>
#include <winhttp.h>

#include <string>
#include <vector>

namespace copysab {

namespace {

constexpr DWORD kTimeoutMs = 5000;
constexpr DWORD kMaxManifestSize = 64 * 1024;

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

bool HttpsGetString(const std::wstring& url, std::string& out) {
    if (!IsHttpsScheme(url)) {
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

    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &components)) {
        return false;
    }

    const HINTERNET session = WinHttpOpen(
        L"CopySAB/1.0",
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0);
    if (!session) {
        return false;
    }

    WinHttpSetTimeouts(session, kTimeoutMs, kTimeoutMs, kTimeoutMs, kTimeoutMs);

    bool success = false;
    const HINTERNET connection = WinHttpConnect(
        session,
        components.lpszHostName,
        components.nPort,
        0);
    if (connection) {
        const HINTERNET request = WinHttpOpenRequest(
            connection,
            L"GET",
            components.lpszUrlPath,
            nullptr,
            WINHTTP_NO_REFERER,
            WINHTTP_DEFAULT_ACCEPT_TYPES,
            WINHTTP_FLAG_SECURE);
        if (request) {
            if (WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                                   WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
                WinHttpReceiveResponse(request, nullptr)) {
                DWORD statusCode = 0;
                DWORD statusSize = sizeof(statusCode);
                if (WinHttpQueryHeaders(request,
                                        WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                        WINHTTP_HEADER_NAME_BY_INDEX,
                                        &statusCode,
                                        &statusSize,
                                        WINHTTP_NO_HEADER_INDEX) &&
                    statusCode == HTTP_STATUS_OK) {
                    out.clear();
                    DWORD totalSize = 0;
                    for (;;) {
                        DWORD available = 0;
                        if (!WinHttpQueryDataAvailable(request, &available)) {
                            break;
                        }
                        if (available == 0) {
                            success = true;
                            break;
                        }
                        if (totalSize + available > kMaxManifestSize) {
                            break;
                        }
                        std::vector<char> buffer(available);
                        DWORD read = 0;
                        if (!WinHttpReadData(request, buffer.data(), available, &read)) {
                            break;
                        }
                        out.append(buffer.data(), read);
                        totalSize += read;
                    }
                }
            }
            WinHttpCloseHandle(request);
        }
        WinHttpCloseHandle(connection);
    }
    WinHttpCloseHandle(session);
    return success;
}

} // namespace

std::optional<UpdateManifest> CheckForUpdate(
    const std::string& manifestUrl,
    const std::string& currentVersion,
    const std::string& channel) {
    if (channel != "stable" && channel != "beta") {
        return std::nullopt;
    }

    const auto current = ParseVersion(currentVersion);
    if (!current) {
        return std::nullopt;
    }

    std::string response;
    if (!HttpsGetString(Widen(manifestUrl), response)) {
        return std::nullopt;
    }

    const auto manifest = ParseManifest(response);
    if (!manifest || manifest->channel != channel) {
        return std::nullopt;
    }

    const auto available = ParseVersion(manifest->version);
    if (!available) {
        return std::nullopt;
    }

    if (CompareVersions(*available, *current) <= 0) {
        return std::nullopt;
    }

    return manifest;
}

} // namespace copysab
