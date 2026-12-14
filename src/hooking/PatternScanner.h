#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace copysab {

struct Pattern {
    std::vector<uint8_t> bytes;
    std::string mask; // 'x' = match, '?' = wildcard
};

class PatternScanner {
public:
    PatternScanner();
    ~PatternScanner();

    PatternScanner(const PatternScanner&) = delete;
    PatternScanner& operator=(const PatternScanner&) = delete;

    bool ParsePattern(const char* idaPattern, Pattern& outPattern) const;

    uintptr_t FindPattern(const void* moduleBase, const Pattern& pattern) const;
    uintptr_t FindPattern(const void* moduleBase, const char* idaPattern) const;

    // Low-level overload for pre-parsed raw pattern/mask arrays.
    uintptr_t FindPattern(const void* moduleBase, const uint8_t* pattern, const char* mask) const;

private:
    bool GetTextSection(const void* moduleBase, const uint8_t*& start, size_t& size) const;
};

} // namespace copysab
