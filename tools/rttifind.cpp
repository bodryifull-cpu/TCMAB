// rttifind.cpp - RTTI/vtable/XREF analysis for Taskbar.View.dll
// MSVC x64 PE mapping, no LoadLibrary (safe mapping only).

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <winnt.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <string>
#include <algorithm>
#include "hde64.h"

using std::vector;
using std::string;

static void fatal(const char* msg) {
    fprintf(stderr, "[!] %s\n", msg);
    exit(1);
}

struct PeFile {
    HANDLE hFile = INVALID_HANDLE_VALUE;
    HANDLE hMap = NULL;
    uint8_t* base = nullptr;
    size_t fileSize = 0;
    IMAGE_NT_HEADERS64* nt = nullptr;
    IMAGE_SECTION_HEADER* sections = nullptr;
    WORD numSections = 0;
    uint64_t imageBase = 0;
    uint32_t imageSize = 0;

    bool map(const wchar_t* path) {
        hFile = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        if (hFile == INVALID_HANDLE_VALUE) return false;
        LARGE_INTEGER sz{};
        if (!GetFileSizeEx(hFile, &sz)) return false;
        fileSize = static_cast<size_t>(sz.QuadPart);
        hMap = CreateFileMappingW(hFile, nullptr, PAGE_READONLY, 0, 0, nullptr);
        if (!hMap) return false;
        base = static_cast<uint8_t*>(MapViewOfFile(hMap, FILE_MAP_READ, 0, 0, 0));
        if (!base) return false;
        auto dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
        if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;
        nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
        if (nt->Signature != IMAGE_NT_SIGNATURE) return false;
        if (nt->FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64) return false;
        sections = IMAGE_FIRST_SECTION(nt);
        numSections = nt->FileHeader.NumberOfSections;
        imageBase = nt->OptionalHeader.ImageBase;
        imageSize = nt->OptionalHeader.SizeOfImage;
        return true;
    }

    void unmap() {
        if (base) UnmapViewOfFile(base);
        if (hMap) CloseHandle(hMap);
        if (hFile != INVALID_HANDLE_VALUE) CloseHandle(hFile);
        base = nullptr; hMap = NULL; hFile = INVALID_HANDLE_VALUE;
    }

    IMAGE_SECTION_HEADER* findSection(const char* name) const {
        for (WORD i = 0; i < numSections; ++i) {
            if (strncmp(reinterpret_cast<const char*>(sections[i].Name), name, IMAGE_SIZEOF_SHORT_NAME) == 0)
                return &sections[i];
        }
        return nullptr;
    }

    uint8_t* rvaToPtr(uint32_t rva) const {
        if (rva == 0 || rva >= imageSize) return nullptr;
        for (WORD i = 0; i < numSections; ++i) {
            const auto& s = sections[i];
            if (rva >= s.VirtualAddress && rva < s.VirtualAddress + s.SizeOfRawData) {
                uint32_t off = rva - s.VirtualAddress + s.PointerToRawData;
                if (off < fileSize) return base + off;
            }
        }
        return nullptr;
    }

    bool rvaInSection(uint32_t rva, const char* name) const {
        auto s = findSection(name);
        if (!s) return false;
        return rva >= s->VirtualAddress && rva < s->VirtualAddress + s->SizeOfRawData;
    }

    uint32_t ptrToRva(const uint8_t* p) const {
        if (!p || p < base || p >= base + fileSize) return 0;
        size_t fileOff = static_cast<size_t>(p - base);
        for (WORD i = 0; i < numSections; ++i) {
            const auto& s = sections[i];
            if (fileOff >= s.PointerToRawData && fileOff < s.PointerToRawData + s.SizeOfRawData) {
                return s.VirtualAddress + static_cast<uint32_t>(fileOff - s.PointerToRawData);
            }
        }
        return 0;
    }
};

static bool isProlog(const uint8_t* p) {
    // Typical x64 MSVC function prologs
    if (p[0] == 0x40 && p[1] == 0x53) return true;                 // push rbx
    if (p[0] == 0x40 && p[1] == 0x55) return true;                 // push rbp
    if (p[0] == 0x48 && p[1] == 0x89 && p[2] == 0x5C) return true; // mov [rsp+?], rbx
    if (p[0] == 0x48 && p[1] == 0x89 && p[2] == 0x6C) return true; // mov [rsp+?], rbp
    if (p[0] == 0x48 && p[1] == 0x89 && p[2] == 0x4C) return true; // mov [rsp+?], rcx
    if (p[0] == 0x48 && p[1] == 0x8B && p[2] == 0xC4) return true; // mov rax, rsp
    if (p[0] == 0x48 && p[1] == 0x83 && p[2] == 0xEC) return true; // sub rsp, imm8
    if (p[0] == 0x48 && p[1] == 0x81 && p[2] == 0xEC) return true; // sub rsp, imm32
    if (p[0] == 0x48 && p[1] == 0x8D && p[2] == 0x6C) return true; // lea rbp, [rsp+?]
    if (p[0] == 0x55) return true;                                 // push rbp (32-bit style)
    if (p[0] == 0x53) return true;                                 // push rbx
    return false;
}

static bool verifyCodeProlog(const PeFile& pe, uint32_t rva) {
    const uint8_t* p = pe.rvaToPtr(rva);
    if (!p) return false;
    hde64s hs{};
    unsigned len = hde64_disasm(p, &hs);
    if (len == 0 || (hs.flags & F_ERROR)) return false;
    if (!isProlog(p)) return false;
    // Disassemble a few more bytes to be sure this is not the middle of an instruction
    const uint8_t* q = p;
    int total = 0;
    for (int i = 0; i < 4 && total < 15; ++i) {
        hde64s h{};
        unsigned l = hde64_disasm(q, &h);
        if (l == 0 || (h.flags & F_ERROR)) return false;
        q += l; total += l;
    }
    return true;
}

static uint32_t findFunctionStart(const PeFile& pe, const IMAGE_SECTION_HEADER* text, uint32_t rva) {
    if (!text) return 0;
    if (rva < text->VirtualAddress || rva >= text->VirtualAddress + text->SizeOfRawData) return 0;
    uint32_t start = text->VirtualAddress;
    uint32_t scan = rva;
    // Walk backwards looking for a prolog, with a reasonable maximum scan distance
    while (scan > start && (rva - scan) < 0x2000) {
        const uint8_t* p = pe.rvaToPtr(scan);
        if (p && isProlog(p)) {
            // Basic sanity: the instruction at scan should not flow into previous bytes
            // (heuristic: previous byte should be the end of an instruction, i.e. ret/int3/nop/padding)
            if (scan > start) {
                const uint8_t* prev = pe.rvaToPtr(scan - 1);
                if (prev) {
                    uint8_t b = *prev;
                    if (b == 0xC3 || b == 0xC2 || b == 0xCC || b == 0x90 || b == 0x00) {
                        return scan;
                    }
                }
            }
        }
        --scan;
    }
    return 0;
}

static const uint8_t* memmem(const uint8_t* hay, size_t hlen, const uint8_t* needle, size_t nlen) {
    if (nlen == 0) return hay;
    if (nlen > hlen) return nullptr;
    for (size_t i = 0; i <= hlen - nlen; ++i) {
        if (memcmp(hay + i, needle, nlen) == 0) return hay + i;
    }
    return nullptr;
}

struct RttiClass {
    string name;
    uint32_t typeDescRva = 0;
    uint32_t colRva = 0;
    uint32_t vfTableRva = 0;
};

int wmain(int argc, wchar_t* argv[]) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    const wchar_t* path = LR"(C:\Windows\SystemApps\MicrosoftWindows.Client.Core_cw5n1h2txyewy\Taskbar.View.dll)";
    if (argc > 1) path = argv[1];

    PeFile pe;
    if (!pe.map(path)) fatal("Failed to map input file");

    auto rdata = pe.findSection(".rdata");
    auto text = pe.findSection(".text");
    if (!rdata) fatal("No .rdata section");
    if (!text) fatal("No .text section");

    printf("RTTI/vtable analysis for: %ls\n", path);
    printf("ImageBase: 0x%llX  ImageSize: 0x%08X\n", pe.imageBase, pe.imageSize);
    printf(".rdata RVA: 0x%08X  Size: 0x%08X\n", rdata->VirtualAddress, rdata->SizeOfRawData);
    printf(".text  RVA: 0x%08X  Size: 0x%08X\n\n", text->VirtualAddress, text->SizeOfRawData);

    // Phase 1: enumerate all valid Complete Object Locators in .rdata
    vector<RttiClass> classes;
    uint8_t* rdataPtr = pe.base + rdata->PointerToRawData;
    uint32_t rdataSize = rdata->SizeOfRawData;

    for (uint32_t off = 0; off + 0x14 < rdataSize; off += 4) {
        uint32_t sig = *reinterpret_cast<uint32_t*>(rdataPtr + off);
        if (sig != 1) continue;
        uint32_t colRva = rdata->VirtualAddress + off;
        uint32_t pSelf = *reinterpret_cast<uint32_t*>(rdataPtr + off + 0x10);
        if (pSelf != colRva) continue;

        uint32_t pTypeDesc = *reinterpret_cast<uint32_t*>(rdataPtr + off + 0x0C);
        const uint8_t* ptd = pe.rvaToPtr(pTypeDesc);
        if (!ptd) continue;
        uint64_t spare = *reinterpret_cast<const uint64_t*>(ptd + 8);
        const char* name = reinterpret_cast<const char*>(ptd + 16);
        size_t maxName = rdataSize - (ptd - rdataPtr) - 16;
        if (maxName > 512) maxName = 512;
        if (name[0] != '.' || name[1] != '?' || name[2] != 'A' || name[3] != 'V') continue;
        if (strnlen_s(name, maxName) >= maxName) continue;
        if (spare != 0) continue;

        RttiClass rc;
        rc.name = name;
        rc.typeDescRva = pTypeDesc;
        rc.colRva = colRva;
        classes.push_back(rc);
    }

    printf("Found %zu valid RTTI Complete Object Locators in .rdata\n", classes.size());

    // Phase 2: locate vftables (pointer to COL in .rdata, next qword = first virtual method)
    vector<RttiClass> taskbarClasses;
    for (auto& rc : classes) {
        bool found = false;
        for (uint32_t off = 0; off + 8 < rdataSize; off += 8) {
            uint64_t val = *reinterpret_cast<uint64_t*>(rdataPtr + off);
            if ((uint32_t)val != rc.colRva) continue;
            uint32_t vftableRva = rdata->VirtualAddress + off + 8;
            if (!pe.rvaInSection(vftableRva, ".rdata")) continue;
            // Try to read first entry to confirm it points to code
            uint64_t first = *reinterpret_cast<uint64_t*>(rdataPtr + off + 8);
            if (first == 0 || (first & 3) != 0) continue; // basic alignment

            RttiClass copy = rc;
            copy.vfTableRva = vftableRva;
            taskbarClasses.push_back(copy);
            found = true;
            // Do not break; a class may have multiple vftables (e.g. IInspectable + class vftable)
        }
    }

    // Filter to TaskbarFrame specifically, but keep others for a count
    printf("Found %zu class/vftable bindings\n\n", taskbarClasses.size());

    // Phase 3: dump TaskbarFrame vftables
    const char* targetClass = ".?AVTaskbarFrame@implementation@Taskbar@winrt@@";
    bool dumpedTarget = false;
    for (const auto& rc : taskbarClasses) {
        if (rc.name.find("TaskbarFrame") == string::npos) continue;
        printf("== Class: %s\n", rc.name.c_str());
        printf("   TypeDescriptor RVA: 0x%08X\n", rc.typeDescRva);
        printf("   COL RVA:            0x%08X\n", rc.colRva);
        printf("   vftable RVA:        0x%08X\n", rc.vfTableRva);
        printf("   #  |  vfunc RVA   | bytes (prolog)\n");
        for (int i = 0; i < 64; ++i) {
            uint32_t entryOff = (rc.vfTableRva - rdata->VirtualAddress) + i * 8;
            if (entryOff + 8 > rdataSize) break;
            uint64_t fnRva64 = *reinterpret_cast<uint64_t*>(rdataPtr + entryOff);
            uint32_t fnRva = (uint32_t)fnRva64;
            if (fnRva == 0) {
                printf("  %2d | (null)       |\n", i);
                continue;
            }
            const uint8_t* fn = pe.rvaToPtr(fnRva);
            bool inText = pe.rvaInSection(fnRva, ".text");
            if (inText && fn) {
                hde64s hs{};
                unsigned len = hde64_disasm(fn, &hs);
                printf("  %2d | 0x%08X | %s", i, fnRva, verifyCodeProlog(pe, fnRva) ? "OK  " : "??  ");
                for (unsigned k = 0; k < 8 && k < len; ++k) printf("%02X ", fn[k]);
                printf("\n");
            } else {
                printf("  %2d | 0x%08X | (not .text)\n", i, fnRva);
            }
        }
        printf("\n");
        if (rc.name == targetClass) dumpedTarget = true;
    }
    if (!dumpedTarget) {
        printf("[?] Exact TypeDescriptor '%s' not found among vftable-bound classes.\n", targetClass);
    }

    // Phase 4: XREF scan for interesting strings
    struct TargetStr {
        const char* label;
        const char* ascii;
        bool wide;
    };
    TargetStr targets[] = {
        { "taskbar-position", "taskbar-position", false },
        { "taskbar-alignment", "taskbar-alignment", false },
        { "stuckBottomLeft", "stuckBottomLeft", false },
        { "stuckBottomRight", "stuckBottomRight", false },
        { "trayBottom", "trayBottom", false },
        { "trayLeft", "trayLeft", false },
        { "trayRight", "trayRight", false },
        { "decorated-UpdateTaskbarLocation", "?UpdateTaskbarLocation@TaskbarFrame@implementation@Taskbar@winrt@@QEAAHXZ", false },
        { "decorated-OnAlignmentChanged", "?OnAlignmentChanged@TaskbarFrame@implementation@Taskbar@winrt@@QEAAHXZ", false },
        { "decorated-UpdateIsSmallFrame", "?UpdateIsSmallFrame@TaskbarFrame@implementation@Taskbar@winrt@@QEAAH_N@Z", false },
        { "decorated-OnGroupingModeChanged", "?OnGroupingModeChanged@TaskbarFrame@implementation@Taskbar@winrt@@QEAAHXZ", false },
    };

    uint8_t* textPtr = pe.base + text->PointerToRawData;
    uint32_t textSize = text->SizeOfRawData;

    printf("== String XREF scan (LEA RIP-relative only)\n");
    for (const auto& t : targets) {
        const uint8_t* found = nullptr;
        size_t searchLen = strlen(t.ascii);
        if (!t.wide) {
            found = memmem(rdataPtr, rdataSize, reinterpret_cast<const uint8_t*>(t.ascii), searchLen + 1); // include null
        } else {
            // build wide version
            vector<uint8_t> wide(searchLen * 2 + 2);
            for (size_t i = 0; i < searchLen; ++i) {
                wide[i * 2] = t.ascii[i];
                wide[i * 2 + 1] = 0;
            }
            found = memmem(rdataPtr, rdataSize, wide.data(), wide.size());
            searchLen = wide.size();
        }
        if (!found) {
            printf("\n[%s] NOT FOUND in .rdata\n", t.label);
            continue;
        }
        uint32_t strRva = pe.ptrToRva(found);
        printf("\n[%s] RVA: 0x%08X\n", t.label, strRva);
        printf("   XREF instruction RVA | function start RVA | prolog OK\n");

        // Linear sweep .text looking for RIP-relative LEA referencing this string
        for (uint32_t off = 0; off < textSize; ) {
            const uint8_t* p = textPtr + off;
            hde64s hs{};
            unsigned len = hde64_disasm(p, &hs);
            if (len == 0 || (hs.flags & F_ERROR)) { ++off; continue; }

            bool isRipRef = false;
            int32_t disp = 0;
            if (hs.opcode == 0x8D && hs.modrm_mod == 0 && hs.modrm_rm == 5) {
                // LEA reg, [rip+disp32]
                isRipRef = true;
                disp = static_cast<int32_t>(hs.disp.disp32);
            }
            // Also catch MOV reg, [rip+disp32] (8B /r with r/m=101)
            else if (hs.opcode == 0x8B && hs.modrm_mod == 0 && hs.modrm_rm == 5) {
                isRipRef = true;
                disp = static_cast<int32_t>(hs.disp.disp32);
            }

            if (isRipRef) {
                uint32_t instRva = text->VirtualAddress + off;
                uint32_t target = instRva + len + disp;
                if (target == strRva) {
                    uint32_t funcRva = findFunctionStart(pe, text, instRva);
                    bool ok = funcRva && verifyCodeProlog(pe, funcRva);
                    printf("   0x%08X           | 0x%08X         | %s\n",
                        instRva, funcRva, ok ? "YES" : "NO/uncertain");
                }
            }
            off += len;
        }
    }

    pe.unmap();
    return 0;
}
