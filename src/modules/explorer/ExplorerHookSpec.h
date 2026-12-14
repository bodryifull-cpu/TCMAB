#pragma once

namespace copysab {

// Symbol + pattern fallback descriptor used by explorer hooks.
// All strings are literals so the array can be constexpr.
struct HookSpec {
    const char* symbolName;
    const char* moduleName;
    const char* idaPattern;
    const char* description;
};

} // namespace copysab
