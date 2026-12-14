#include "HookEngine.h"

#include <MinHook.h>
#include <algorithm>
#include <cstdio>

namespace copysab {

std::atomic<int> HookEngine::s_initCount{0};
std::mutex HookEngine::s_initMutex;

HookEngine::HookEngine() = default;

HookEngine::~HookEngine() {
    RemoveAll();
    ShutdownIfUnused();
}

bool HookEngine::EnsureInitialized() {
    std::lock_guard<std::mutex> lock(s_initMutex);
    if (s_initCount.fetch_add(1) == 0) {
        const MH_STATUS status = MH_Initialize();
        if (status != MH_OK) {
            s_initCount.fetch_sub(1);
            fprintf(stderr, "[HookEngine] MH_Initialize failed: %d\n", status);
            return false;
        }
    }
    return true;
}

void HookEngine::ShutdownIfUnused() {
    std::lock_guard<std::mutex> lock(s_initMutex);
    if (s_initCount.fetch_sub(1) == 1) {
        const MH_STATUS status = MH_Uninitialize();
        if (status != MH_OK) {
            fprintf(stderr, "[HookEngine] MH_Uninitialize failed: %d\n", status);
        }
    }
}

bool HookEngine::Install(void* target, void* detour, void** original) {
    if (target == nullptr || detour == nullptr || original == nullptr) {
        return false;
    }

    std::lock_guard<std::mutex> lock(m_mutex);

    if (!EnsureInitialized()) {
        return false;
    }

    MH_STATUS status = MH_CreateHook(target, detour, original);
    if (status != MH_OK) {
        fprintf(stderr, "[HookEngine] MH_CreateHook failed: %d\n", status);
        return false;
    }

    status = MH_EnableHook(target);
    if (status != MH_OK) {
        fprintf(stderr, "[HookEngine] MH_EnableHook failed: %d\n", status);
        MH_RemoveHook(target);
        return false;
    }

    m_hooks.push_back(target);
    return true;
}

bool HookEngine::Remove(void* target) {
    if (target == nullptr) {
        return false;
    }

    std::lock_guard<std::mutex> lock(m_mutex);

    MH_STATUS status = MH_DisableHook(target);
    if (status != MH_OK) {
        fprintf(stderr, "[HookEngine] MH_DisableHook failed: %d\n", status);
        return false;
    }

    status = MH_RemoveHook(target);
    if (status != MH_OK) {
        fprintf(stderr, "[HookEngine] MH_RemoveHook failed: %d\n", status);
        return false;
    }

    auto it = std::find(m_hooks.begin(), m_hooks.end(), target);
    if (it != m_hooks.end()) {
        m_hooks.erase(it);
    }

    return true;
}

bool HookEngine::RemoveAll() {
    std::lock_guard<std::mutex> lock(m_mutex);

    if (m_hooks.empty()) {
        return true;
    }

    for (void* target : m_hooks) {
        MH_STATUS status = MH_DisableHook(target);
        if (status != MH_OK) {
            fprintf(stderr, "[HookEngine] MH_DisableHook failed: %d\n", status);
        }
    }

    for (void* target : m_hooks) {
        MH_STATUS status = MH_RemoveHook(target);
        if (status != MH_OK) {
            fprintf(stderr, "[HookEngine] MH_RemoveHook failed: %d\n", status);
        }
    }

    m_hooks.clear();
    return true;
}

} // namespace copysab
