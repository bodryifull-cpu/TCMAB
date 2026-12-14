#include "PatternScanner.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdlib>
#include <cstring>

namespace copysab {

namespace {

bool IsValidProtection(DWORD protect) {
    return (protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE |
                       PAGE_EXECUTE_WRITECOPY | PAGE_READONLY | PAGE_READWRITE)) != 0;
}

} // namespace

PatternScanner::PatternScanner() = default;
PatternScanner::~PatternScanner() = default;

bool PatternScanner::ParsePattern(const char* idaPattern, Pattern& outPattern) const {
    outPattern.bytes.clear();
    outPattern.mask.clear();

    if (idaPattern == nullptr) {
        return false;
    }

    Pattern parsed;
    const char* p = idaPattern;
    while (*p != '\0') {
        while (*p == ' ' || *p == '\t') {
            ++p;
        }
        if (*p == '\0') {
            break;
        }

        if (*p == '?') {
            parsed.bytes.push_back(0);
            parsed.mask.push_back('?');
            ++p;
            if (*p == '?') {
                ++p;
            }
        } else {
            if (p[0] == '\0') {
                return false;
            }

            char byteStr[3] = {p[0], p[1] != '\0' ? p[1] : '\0', '\0'};
            char* end = nullptr;
            const unsigned long value = strtoul(byteStr, &end, 16);
            const size_t consumed = static_cast<size_t>(end - byteStr);
            if (consumed == 0 || (consumed != 1 && consumed != 2) || value > 0xFFu) {
                return false;
            }

            parsed.bytes.push_back(static_cast<uint8_t>(value));
            parsed.mask.push_back('x');
            p += consumed;
        }
    }

    if (parsed.mask.empty()) {
        return false;
    }

    outPattern = parsed;
    return true;
}

bool PatternScanner::GetTextSection(const void* moduleBase, const uint8_t*& start, size_t& size) const {
    const auto base = reinterpret_cast<const uint8_t*>(moduleBase);
    const auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos == nullptr || dos->e_magic != IMAGE_DOS_SIGNATURE) {
        return false;
    }

    const auto nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) {
        return false;
    }

    const auto section = IMAGE_FIRST_SECTION(nt);
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
        if (std::memcmp(section[i].Name, ".text", 5) == 0) {
            start = base + section[i].VirtualAddress;
            size = section[i].Misc.VirtualSize;
            return size != 0;
        }
    }

    return false;
}

uintptr_t PatternScanner::FindPattern(const void* moduleBase, const uint8_t* pattern, const char* mask) const {
    if (moduleBase == nullptr || pattern == nullptr || mask == nullptr) {
        return 0;
    }

    const uint8_t* textStart = nullptr;
    size_t textSize = 0;
    if (!GetTextSection(moduleBase, textStart, textSize)) {
        return 0;
    }

    const size_t patternLen = std::strlen(mask);
    if (patternLen == 0) {
        return 0;
    }

    const uint8_t* textEnd = textStart + textSize;
    const uint8_t* current = textStart;

    while (current + patternLen <= textEnd) {
        MEMORY_BASIC_INFORMATION mbi = {};
        if (VirtualQuery(current, &mbi, sizeof(mbi)) == 0) {
            break;
        }

        if (mbi.State == MEM_COMMIT && IsValidProtection(mbi.Protect)) {
            const uint8_t* regionStart = static_cast<const uint8_t*>(mbi.BaseAddress);
            const uint8_t* regionEnd = regionStart + mbi.RegionSize;

            const uint8_t* scanBegin = (current > regionStart) ? current : regionStart;
            const uint8_t* scanEnd = (regionEnd < textEnd) ? regionEnd : textEnd;

            for (const uint8_t* p = scanBegin; p + patternLen <= scanEnd; ++p) {
                bool found = true;
                for (size_t i = 0; i < patternLen; ++i) {
                    if (mask[i] == 'x' && p[i] != pattern[i]) {
                        found = false;
                        break;
                    }
                }
                if (found) {
                    return reinterpret_cast<uintptr_t>(p);
                }
            }
        }

        const uint8_t* next = static_cast<const uint8_t*>(mbi.BaseAddress) + mbi.RegionSize;
        if (next <= current) {
            break;
        }
        current = next;
    }

    return 0;
}

uintptr_t PatternScanner::FindPattern(const void* moduleBase, const Pattern& pattern) const {
    if (pattern.bytes.empty() || pattern.bytes.size() != pattern.mask.size()) {
        return 0;
    }
    return FindPattern(moduleBase, pattern.bytes.data(), pattern.mask.c_str());
}

uintptr_t PatternScanner::FindPattern(const void* moduleBase, const char* idaPattern) const {
    Pattern pattern;
    if (!ParsePattern(idaPattern, pattern)) {
        return 0;
    }
    return FindPattern(moduleBase, pattern);
}

} // namespace copysab
