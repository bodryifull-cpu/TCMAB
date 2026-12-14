#include <gtest/gtest.h>

#include "SymbolResolver.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace copysab {

TEST(SymbolResolver, ResolveKnownKernel32Export) {
    const HMODULE kernel32 = GetModuleHandleW(L"kernel32.dll");
    ASSERT_NE(kernel32, nullptr);

    SymbolResolver resolver;
    if (!resolver.InitializeForCurrentProcess(kernel32)) {
        GTEST_SKIP() << "Symbol resolver initialization failed (dbghelp unavailable?)";
    }

    const uintptr_t resolved = resolver.Resolve("GetProcAddress");
    const uintptr_t exported = reinterpret_cast<uintptr_t>(GetProcAddress(kernel32, "GetProcAddress"));

    if (resolved == 0) {
        GTEST_SKIP() << "Kernel32 PDB symbols are not available (no network or local cache)";
    }

    EXPECT_EQ(resolved, exported);
}

TEST(SymbolResolver, ResolveMissingSymbolReturnsZero) {
    const HMODULE kernel32 = GetModuleHandleW(L"kernel32.dll");
    ASSERT_NE(kernel32, nullptr);

    SymbolResolver resolver;
    if (!resolver.InitializeForCurrentProcess(kernel32)) {
        GTEST_SKIP() << "Symbol resolver initialization failed";
    }

    const uintptr_t resolved = resolver.Resolve("CopySAB_DoesNotExist_12345");
    EXPECT_EQ(resolved, 0u);
}

} // namespace copysab
