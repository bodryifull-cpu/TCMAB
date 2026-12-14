#pragma once

#include <cstdint>
#include <string>

namespace copysab {

class Injector {
public:
    static uint32_t FindExplorerPid();

    bool InjectIntoProcess(uint32_t pid, const std::wstring& dllPath);
    bool InjectIntoExplorer(const std::wstring& dllPath);
};

} // namespace copysab
