#include "TaskbarHookSpec.h"

#include "Logger.h"

#include <cstring>

namespace copysab {

namespace {

std::wstring WidenName(const char* name) {
    if (name == nullptr) {
        return L"<unnamed>";
    }
    return std::wstring(name, name + std::strlen(name));
}

} // namespace

void SymbolResolverCache::Register(HMODULE module, SymbolResolver& resolver) {
    m_registered[module] = &resolver;
}

SymbolResolver* SymbolResolverCache::Get(HMODULE module) {
    if (module == nullptr) {
        return nullptr;
    }

    auto registeredIt = m_registered.find(module);
    if (registeredIt != m_registered.end()) {
        return registeredIt->second;
    }

    auto ownedIt = m_owned.find(module);
    if (ownedIt != m_owned.end()) {
        return ownedIt->second.get();
    }

    auto resolver = std::make_unique<SymbolResolver>();
    if (!resolver->InitializeForCurrentProcess(module)) {
        Logger::Error(L"SymbolResolverCache: failed to initialize symbols for module");
        return nullptr;
    }

    SymbolResolver* ptr = resolver.get();
    m_owned[module] = std::move(resolver);
    return ptr;
}

bool InstallHookSpec(HookEngine& engine,
                     SymbolResolver& resolver,
                     PatternScanner& scanner,
                     const HookSpec& spec,
                     void** installedTarget) {
    if (installedTarget != nullptr) {
        *installedTarget = nullptr;
    }
    if (spec.original != nullptr) {
        *spec.original = nullptr;
    }

    if (spec.detour == nullptr || spec.original == nullptr || spec.module == nullptr) {
        Logger::Error(L"InstallHookSpec: invalid spec '{}'", WidenName(spec.name));
        return false;
    }

    for (const char* candidate : spec.symbolCandidates) {
        if (candidate == nullptr) {
            continue;
        }

        const uintptr_t address = resolver.Resolve(candidate);
        if (address != 0) {
            void* target = reinterpret_cast<void*>(address);
            if (engine.Install(target, spec.detour, spec.original)) {
                Logger::Info(L"Installed hook '{}' via symbol '{}'", WidenName(spec.name), WidenName(candidate));
                if (installedTarget != nullptr) {
                    *installedTarget = target;
                }
                return true;
            }
            Logger::Warn(L"Resolved symbol '{}' for hook '{}' but installation failed", WidenName(candidate), WidenName(spec.name));
        }
    }

    if (spec.patternFallback != nullptr && spec.patternFallback[0] != '\0') {
        const uintptr_t address = scanner.FindPattern(spec.module, spec.patternFallback);
        if (address != 0) {
            void* target = reinterpret_cast<void*>(address);
            if (engine.Install(target, spec.detour, spec.original)) {
                Logger::Info(L"Installed hook '{}' via pattern fallback", WidenName(spec.name));
                if (installedTarget != nullptr) {
                    *installedTarget = target;
                }
                return true;
            }
            Logger::Warn(L"Pattern fallback resolved for hook '{}' but installation failed", WidenName(spec.name));
        }
    }

    Logger::Warn(L"Could not install hook '{}': no symbol matched and pattern fallback failed", WidenName(spec.name));
    return false;
}

} // namespace copysab
