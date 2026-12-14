#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace copysab {

class SymbolResolver {
public:
    SymbolResolver();
    ~SymbolResolver();

    SymbolResolver(const SymbolResolver&) = delete;
    SymbolResolver& operator=(const SymbolResolver&) = delete;

    bool Initialize(const std::wstring& modulePath);
    bool InitializeForCurrentProcess(HMODULE moduleBase);
    void Cleanup();

    uintptr_t Resolve(const std::string& symbolName) const;

private:
    static std::atomic<int> s_initCount;
    static std::mutex s_initMutex;

    HANDLE m_process;
    DWORD64 m_base;
    bool m_initialized;
    bool m_moduleLoaded;

    bool EnsureInitialized();
    void ShutdownIfUnused();
};

} // namespace copysab
