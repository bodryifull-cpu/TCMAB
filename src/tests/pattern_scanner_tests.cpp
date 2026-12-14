#include <gtest/gtest.h>

#include "PatternScanner.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace copysab {

// Place a known byte sequence inside the .text section so the scanner can find it.
// Unique markers at both ends make accidental matches elsewhere extremely unlikely.
#pragma warning(push)
#pragma warning(disable : 4325) // attributes for standard section ".text" are ignored
#pragma section(".text", read, execute)
__declspec(allocate(".text")) const unsigned char kKnownTextBytes[] = {
    0xDE, 0xAD, 0xC0, 0xDE,       // unique start marker
    0x48, 0x89, 0x5C, 0x24, 0x08, // mov [rsp+0x08], rbx
    0x48, 0x89, 0x6C, 0x24, 0x10, // mov [rsp+0x10], rbp
    0x48, 0x89, 0x74, 0x24, 0x18, // mov [rsp+0x18], rsi
    0xC3,                         // ret
    0xC0, 0xDE, 0xAD, 0xDE        // unique end marker
};
#pragma warning(pop)

TEST(PatternScanner, ParsesIdaPattern) {
    PatternScanner scanner;
    Pattern pattern;

    ASSERT_TRUE(scanner.ParsePattern("48 89 ? ? 8B", pattern));
    ASSERT_EQ(pattern.bytes.size(), 5u);
    EXPECT_EQ(pattern.mask, "xx??x");
    EXPECT_EQ(pattern.bytes[0], 0x48u);
    EXPECT_EQ(pattern.bytes[1], 0x89u);
    EXPECT_EQ(pattern.bytes[4], 0x8Bu);
}

TEST(PatternScanner, ParsesDoubleWildcard) {
    PatternScanner scanner;
    Pattern pattern;

    ASSERT_TRUE(scanner.ParsePattern("48 ?? ?? 8B", pattern));
    EXPECT_EQ(pattern.mask, "x??x");
    EXPECT_EQ(pattern.bytes.size(), 4u);
}

TEST(PatternScanner, FindsKnownPatternInTextSection) {
    const HMODULE self = GetModuleHandle(nullptr);
    ASSERT_NE(self, nullptr);

    PatternScanner scanner;
    const uintptr_t found = scanner.FindPattern(
        self, "DE AD C0 DE 48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 C3");

    ASSERT_NE(found, 0u);
    EXPECT_EQ(found, reinterpret_cast<uintptr_t>(kKnownTextBytes));
}

TEST(PatternScanner, FindsKnownPatternWithWildcards) {
    const HMODULE self = GetModuleHandle(nullptr);
    ASSERT_NE(self, nullptr);

    PatternScanner scanner;
    const uintptr_t found = scanner.FindPattern(
        self, "DE AD C0 DE 48 89 ? ? ? 48 89 ? ? ? 48 89 ? ? ? C3");

    ASSERT_NE(found, 0u);
    EXPECT_EQ(found, reinterpret_cast<uintptr_t>(kKnownTextBytes));
}

TEST(PatternScanner, ReturnsZeroForMissingPattern) {
    const HMODULE self = GetModuleHandle(nullptr);
    ASSERT_NE(self, nullptr);

    PatternScanner scanner;
    const uintptr_t found = scanner.FindPattern(self, "DE AD BE EF CA FE BA BE");
    EXPECT_EQ(found, 0u);
}

TEST(PatternScanner, ReturnsZeroForInvalidPattern) {
    PatternScanner scanner;
    Pattern pattern;

    EXPECT_FALSE(scanner.ParsePattern("48 ZZ 8B", pattern));
    EXPECT_EQ(pattern.mask.size(), 0u);
}

} // namespace copysab
