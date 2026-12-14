#pragma once

#include <format>
#include <string>

namespace copysab {

class Logger {
public:
    static bool Init(const std::wstring& path = {});
    static void Flush();

    static void Info(const std::wstring& message);
    static void Warn(const std::wstring& message);
    static void Error(const std::wstring& message);

    template <typename... Args>
    static void Info(std::wformat_string<Args...> fmt, Args&&... args) {
        Info(std::format(fmt, std::forward<Args>(args)...));
    }

    template <typename... Args>
    static void Warn(std::wformat_string<Args...> fmt, Args&&... args) {
        Warn(std::format(fmt, std::forward<Args>(args)...));
    }

    template <typename... Args>
    static void Error(std::wformat_string<Args...> fmt, Args&&... args) {
        Error(std::format(fmt, std::forward<Args>(args)...));
    }

private:
    Logger() = default;
};

} // namespace copysab
