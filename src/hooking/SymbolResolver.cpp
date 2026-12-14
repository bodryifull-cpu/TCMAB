#include "SymbolResolver.h"

#include <dbghelp.h>
#include <cstdio>

namespace copysab {

namespace {

constexpr DWORD kSymOptions = SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_LOAD_LINES;

constexpr wchar_t kDefaultSymbolPath[] =
    L"srv*C:\\symbols*https://msdl.microsoft.com/download/symbols";

std::wstring GetSymbolSearchPath() {
    wchar_t* env = nullptr;
    size_t envLen = 0;
    if (_wdupenv_s(&env, &envLen, L"_NT_SYMBOL_PATH") == 0 && env != nullptr) {
        std::wstring value(env);
        free(env);
        if (!value.empty()) {
            return value;
        }
    }
    return std::wstring(kDefaultSymbolPath);
}

DWORD GetModuleSize(HMODULE module) {
    const auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(module);
    if (dos == nullptr || dos->e_magic != IMAGE_DOS_SIGNATURE) {
        return 0;
    }

    const auto nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(
        reinterpret_cast<const uint8_t*>(module) + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) {
        return 0;
    }

    return nt->OptionalHeader.SizeOfImage;
}

} // namespace

std::atomic<int> SymbolResolver::s_initCount{0};
std::mutex SymbolResolver::s_initMutex;

SymbolResolver::SymbolResolver()
    : m_process(GetCurrentProcess())
    , m_base(0)
    , m_initialized(false)
    , m_moduleLoaded(false) {
}

SymbolResolver::~SymbolResolver() {
    Cleanup();
}

bool SymbolResolver::EnsureInitialized() {
    std::lock_guard<std::mutex> lock(s_initMutex);
    if (s_initCount.fetch_add(1) == 0) {
        SymSetOptions(kSymOptions);

        const std::wstring searchPath = GetSymbolSearchPath();
        if (!SymInitializeW(m_process, searchPath.c_str(), FALSE)) {
            const DWORD error = GetLastError();
            s_initCount.fetch_sub(1);
            fprintf(stderr, "[SymbolResolver] SymInitializeW failed: %lu\n", error);
            return false;
        }
    }
    m_initialized = true;
    return true;
}

void SymbolResolver::ShutdownIfUnused() {
    std::lock_guard<std::mutex> lock(s_initMutex);
    if (m_initialized && s_initCount.fetch_sub(1) == 1) {
        if (!SymCleanup(m_process)) {
            fprintf(stderr, "[SymbolResolver] SymCleanup failed: %lu\n", GetLastError());
        }
    }
    m_initialized = false;
}

bool SymbolResolver::Initialize(const std::wstring& modulePath) {
    if (m_initialized) {
        return true;
    }

    if (!EnsureInitialized()) {
        return false;
    }

    const DWORD64 base = SymLoadModuleExW(
        m_process,
        nullptr,
        modulePath.c_str(),
        nullptr,
        0,
        0,
        nullptr,
        0);

    if (base == 0) {
        const DWORD error = GetLastError();
        fprintf(stderr, "[SymbolResolver] SymLoadModuleExW failed: %lu\n", error);
        Cleanup();
        return false;
    }

    m_base = base;
    m_moduleLoaded = true;
    return true;
}

bool SymbolResolver::InitializeForCurrentProcess(HMODULE moduleBase) {
    if (m_initialized) {
        return true;
    }

    if (!EnsureInitialized()) {
        return false;
    }

    const DWORD moduleSize = GetModuleSize(moduleBase);
    if (moduleSize == 0) {
        fprintf(stderr, "[SymbolResolver] GetModuleSize failed\n");
        Cleanup();
        return false;
    }

    const DWORD64 base = SymLoadModuleExW(
        m_process,
        nullptr,
        nullptr,
        nullptr,
        reinterpret_cast<DWORD64>(moduleBase),
        moduleSize,
        nullptr,
        0);

    if (base == 0) {
        const DWORD error = GetLastError();
        fprintf(stderr, "[SymbolResolver] SymLoadModuleExW failed: %lu\n", error);
        Cleanup();
        return false;
    }

    m_base = base;
    m_moduleLoaded = true;
    return true;
}

void SymbolResolver::Cleanup() {
    if (m_moduleLoaded) {
        SymUnloadModule64(m_process, m_base);
        m_moduleLoaded = false;
        m_base = 0;
    }

    ShutdownIfUnused();
}

uintptr_t SymbolResolver::Resolve(const std::string& symbolName) const {
    if (!m_initialized) {
        fprintf(stderr, "[SymbolResolver] Resolve called before Initialize\n");
        return 0;
    }

    const int wideLen = MultiByteToWideChar(CP_UTF8, 0, symbolName.c_str(), -1, nullptr, 0);
    if (wideLen <= 0) {
        fprintf(stderr, "[SymbolResolver] invalid symbol name '%s'\n", symbolName.c_str());
        return 0;
    }
    std::wstring wideName(static_cast<size_t>(wideLen) - 1, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, symbolName.c_str(), -1, wideName.data(), wideLen);

    alignas(SYMBOL_INFOW) char buffer[sizeof(SYMBOL_INFOW) + MAX_SYM_NAME * sizeof(wchar_t)] = {};
    PSYMBOL_INFOW symbol = reinterpret_cast<PSYMBOL_INFOW>(buffer);
    symbol->SizeOfStruct = sizeof(SYMBOL_INFOW);
    symbol->MaxNameLen = MAX_SYM_NAME;

    if (!SymFromNameW(m_process, wideName.c_str(), symbol)) {
        const DWORD error = GetLastError();
        fprintf(stderr, "[SymbolResolver] SymFromNameW('%s') failed: %lu\n", symbolName.c_str(), error);
        return 0;
    }

    return static_cast<uintptr_t>(symbol->Address);
}

} // namespace copysab
