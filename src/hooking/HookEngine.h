#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <type_traits>
#include <vector>

namespace copysab {

class HookEngine {
public:
    HookEngine();
    ~HookEngine();

    HookEngine(const HookEngine&) = delete;
    HookEngine& operator=(const HookEngine&) = delete;

    bool Install(void* target, void* detour, void** original);
    bool Remove(void* target);
    bool RemoveAll();

    template <typename T>
    bool InstallTyped(T target, T detour, T* original) {
        static_assert(std::is_pointer_v<T>, "InstallTyped requires a function pointer type");
        return Install(reinterpret_cast<void*>(target),
                       reinterpret_cast<void*>(detour),
                       reinterpret_cast<void**>(original));
    }

private:
    static std::atomic<int> s_initCount;
    static std::mutex s_initMutex;
    std::mutex m_mutex;
    std::vector<void*> m_hooks;

    bool EnsureInitialized();
    void ShutdownIfUnused();
};

} // namespace copysab
