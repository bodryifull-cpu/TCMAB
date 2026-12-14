#include "Updater.h"

#include "AuthenticodeVerifier.h"
#include "Logger.h"
#include "UpdateChecker.h"
#include "UpdateDownloader.h"

#include <windows.h>

#include <filesystem>
#include <string>

namespace copysab {

namespace {

std::wstring ToWstring(const std::string& text) {
    return std::wstring(text.begin(), text.end());
}

std::wstring GetDownloadDirectory(const std::wstring& requested) {
    if (!requested.empty()) {
        return requested;
    }

    wchar_t buffer[MAX_PATH]{};
    DWORD len = GetTempPath2W(static_cast<DWORD>(std::size(buffer)), buffer);
    if (len == 0 || len >= std::size(buffer)) {
        len = GetTempPathW(static_cast<DWORD>(std::size(buffer)), buffer);
        if (len == 0 || len >= std::size(buffer)) {
            return L".";
        }
    }

    std::wstring path(buffer);
    if (!path.empty() && path.back() != L'\\' && path.back() != L'/') {
        path += L'\\';
    }
    return path + L"CopySAB";
}

std::wstring GetFileNameFromUrl(const std::string& url) {
    const size_t slash = url.find_last_of('/');
    if (slash != std::string::npos && slash + 1 < url.size()) {
        const std::string name = url.substr(slash + 1);
        if (!name.empty() && name.find_first_of("\\/:*?\"<>|") == std::string::npos) {
            return ToWstring(name);
        }
    }
    return L"update.msi";
}

bool ContainsDangerousCommandLineChars(const std::wstring& path) {
    return path.find_first_of(L"\"<>|&^%\n\r\t") != std::wstring::npos;
}

bool RunMsiInstall(const std::wstring& packagePath, std::wstring& error) {
    constexpr size_t kMaxCommandLinePath = 32767;
    if (packagePath.empty() || packagePath.size() > kMaxCommandLinePath ||
        ContainsDangerousCommandLineChars(packagePath)) {
        error = L"Installer package path contains unsafe characters or is too long";
        return false;
    }

    const std::wstring commandLine =
        L"msiexec.exe /i \"" + packagePath + L"\" /qb /norestart";

    STARTUPINFOW startupInfo{};
    startupInfo.cb = sizeof(startupInfo);
    PROCESS_INFORMATION processInfo{};

    std::vector<wchar_t> commandBuffer(commandLine.begin(), commandLine.end());
    commandBuffer.push_back(L'\0');

    if (!CreateProcessW(
            nullptr,
            commandBuffer.data(),
            nullptr,
            nullptr,
            FALSE,
            0,
            nullptr,
            nullptr,
            &startupInfo,
            &processInfo)) {
        error = L"Failed to start installer: " + std::to_wstring(GetLastError());
        return false;
    }

    constexpr DWORD kInstallTimeoutMs = 10 * 60 * 1000;
    const DWORD waitResult = WaitForSingleObject(processInfo.hProcess, kInstallTimeoutMs);

    bool success = false;
    if (waitResult == WAIT_OBJECT_0) {
        DWORD exitCode = 0;
        if (GetExitCodeProcess(processInfo.hProcess, &exitCode)) {
            if (exitCode == 0 || exitCode == 3010) {
                success = true;
            } else {
                error = L"Installer exited with code " + std::to_wstring(exitCode);
            }
        } else {
            error = L"Failed to query installer exit code";
        }
    } else {
        error = L"Installer wait timed out or failed";
        if (!TerminateProcess(processInfo.hProcess, 1)) {
            Logger::Warn(L"Failed to terminate installer process: {}",
                         std::to_wstring(GetLastError()));
        }
    }

    CloseHandle(processInfo.hProcess);
    CloseHandle(processInfo.hThread);
    return success;
}

} // namespace

UpdateResult RunUpdateCycle(const UpdaterOptions& options) {
    Logger::Info(L"Checking for update from {}", ToWstring(options.manifestUrl));

    const auto manifest = CheckForUpdate(options.manifestUrl, options.currentVersion, options.channel);
    if (!manifest) {
        return {UpdateStatus::NoUpdate, {}};
    }

    Logger::Info(L"Update available: version {}", ToWstring(manifest->version));

    std::error_code ec;
    const std::wstring downloadDir = GetDownloadDirectory(options.downloadDirectory);
    std::filesystem::create_directories(downloadDir, ec);
    if (ec) {
        return {UpdateStatus::Error, L"Failed to create download directory"};
    }

    const std::wstring packagePath = downloadDir + L"\\" + GetFileNameFromUrl(manifest->url);

    if (!Download(manifest->url, packagePath)) {
        return {UpdateStatus::Error, L"Failed to download update package"};
    }

    Logger::Info(L"Downloaded update package to {}", packagePath);

    if (!VerifySha256(packagePath, manifest->sha256)) {
        std::filesystem::remove(packagePath, ec);
        if (ec) {
            Logger::Warn(L"Could not remove tampered package {}: {}",
                         packagePath,
                         std::to_wstring(ec.value()));
        }
        return {UpdateStatus::Error, L"Update package hash mismatch"};
    }

    Logger::Info(L"Update package hash verified");

    const auto signatureResult =
        VerifyAuthenticodeSignature(packagePath, options.allowedThumbprints);
    if (!signatureResult.success) {
        std::filesystem::remove(packagePath, ec);
        if (ec) {
            Logger::Warn(L"Could not remove package with invalid signature {}: {}",
                         packagePath,
                         std::to_wstring(ec.value()));
        }
        return {UpdateStatus::Error,
                L"Update package signature verification failed: " + signatureResult.error};
    }

    Logger::Info(L"Update package Authenticode signature verified (thumbprint: {})",
                 ToWstring(signatureResult.thumbprint));

    if (!options.allowInstall) {
        return {UpdateStatus::UpdateReady, {}};
    }

    std::wstring installError;
    if (!RunMsiInstall(packagePath, installError)) {
        return {UpdateStatus::Error, installError};
    }

    Logger::Info(L"Update installed successfully");
    return {UpdateStatus::Installed, {}};
}

} // namespace copysab
