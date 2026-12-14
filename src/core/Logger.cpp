#include "Logger.h"

#include <windows.h>

#include <filesystem>
#include <fstream>
#include <mutex>
#include <chrono>
#include <ctime>

namespace copysab {

namespace {

std::mutex g_mutex;
std::wofstream g_logFile;
std::wstring g_logPath;

std::wstring GetTimestamp() {
    const auto now = std::chrono::system_clock::now();
    const auto time = std::chrono::system_clock::to_time_t(now);
    struct tm localTime {};
    localtime_s(&localTime, &time);
    wchar_t buffer[64]{};
    wcsftime(buffer, std::size(buffer), L"%Y-%m-%d %H:%M:%S", &localTime);
    return buffer;
}

std::wstring GetLogFilePath(const std::wstring& dir) {
    const auto now = std::chrono::system_clock::now();
    const auto time = std::chrono::system_clock::to_time_t(now);
    struct tm localTime {};
    localtime_s(&localTime, &time);
    wchar_t buffer[32]{};
    wcsftime(buffer, std::size(buffer), L"%Y%m%d", &localTime);
    return dir + L"\\copysab-" + buffer + L".log";
}

std::wstring GetProgramDataPath() {
    wchar_t buffer[MAX_PATH]{};
    const DWORD len = GetEnvironmentVariableW(L"ProgramData", buffer, static_cast<DWORD>(std::size(buffer)));
    if (len == 0 || len >= std::size(buffer)) {
        return {};
    }
    return std::wstring(buffer) + L"\\CopySAB\\logs";
}

std::wstring GetTempLogPath() {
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
    return path + L"CopySAB\\logs";
}

void WriteLine(const std::wstring& level, const std::wstring& message) {
    std::lock_guard<std::mutex> lock(g_mutex);
    const std::wstring line = GetTimestamp() + L" [" + level + L"] " + message;
    if (g_logFile.is_open()) {
        g_logFile << line << std::endl;
    }
    OutputDebugStringW((line + L"\n").c_str());
}

} // namespace

bool Logger::Init(const std::wstring& path) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_logFile.is_open()) {
        g_logFile.flush();
        g_logFile.close();
    }

    std::wstring logDir = path;
    if (logDir.empty()) {
        logDir = GetProgramDataPath();
    }

    std::error_code ec;
    std::filesystem::create_directories(logDir, ec);
    if (ec) {
        logDir = GetTempLogPath();
        std::filesystem::create_directories(logDir, ec);
        if (ec) {
            return false;
        }
    }

    g_logPath = GetLogFilePath(logDir);
    g_logFile.open(g_logPath, std::ios::out | std::ios::app);
    return g_logFile.is_open();
}

void Logger::Flush() {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_logFile.is_open()) {
        g_logFile.flush();
    }
}

void Logger::Info(const std::wstring& message) {
    WriteLine(L"INFO", message);
}

void Logger::Warn(const std::wstring& message) {
    WriteLine(L"WARN", message);
}

void Logger::Error(const std::wstring& message) {
    WriteLine(L"ERROR", message);
}

} // namespace copysab
