#pragma once

#include <memory>
#include <span>
#include <unordered_map>

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "HookEngine.h"
#include "PatternScanner.h"
#include "SymbolResolver.h"

namespace copysab {

struct HookSpec {
    const char* name;
    HMODULE module;
    const wchar_t* moduleName;
    std::span<const char* const> symbolCandidates;
    const char* patternFallback;
    void* detour;
    void** original;
};

class SymbolResolverCache {
public:
    SymbolResolverCache() = default;
    ~SymbolResolverCache() = default;

    SymbolResolverCache(const SymbolResolverCache&) = delete;
    SymbolResolverCache& operator=(const SymbolResolverCache&) = delete;

    // Registers an externally owned resolver for a module.
    void Register(HMODULE module, SymbolResolver& resolver);

    // Returns a resolver for the module, creating one if necessary.
    // Returns nullptr if symbols cannot be initialized for the module.
    SymbolResolver* Get(HMODULE module);

private:
    std::unordered_map<HMODULE, SymbolResolver*> m_registered;
    std::unordered_map<HMODULE, std::unique_ptr<SymbolResolver>> m_owned;
};

bool InstallHookSpec(HookEngine& engine,
                     SymbolResolver& resolver,
                     PatternScanner& scanner,
                     const HookSpec& spec,
                     void** installedTarget = nullptr);

} // namespace copysab
