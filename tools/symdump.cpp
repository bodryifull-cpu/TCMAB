// symdump: enumerate PDB symbols for a module via Microsoft Symbol Server.
// Build: cl /MT /EHsc /W4 symdump.cpp /link dbghelp.lib
// Usage: symdump.exe <module-path> <wildcard-mask>
// Output: RVA<TAB>undecorated_name (one symbol per line)
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dbghelp.h>
#include <cstdio>
#include <cstdlib>
#include <string>

#pragma comment(lib, "dbghelp.lib")

namespace {

constexpr DWORD kSymOptions = SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_LOAD_LINES;
constexpr wchar_t kDefaultSymbolPath[] =
    L"srv*C:\\symbols*https://msdl.microsoft.com/download/symbols";

struct EnumContext {
    DWORD64 modBase;
    ULONG matched;
};

std::wstring GetSymbolSearchPath() {
    wchar_t* env = nullptr;
    size_t envLen = 0;
    if (_wdupenv_s(&env, &envLen, L"_NT_SYMBOL_PATH") == 0 && env != nullptr) {
        std::wstring value(env);
        free(env);
        if (!value.empty()) {
            return value;
        }
    }
    return std::wstring(kDefaultSymbolPath);
}

BOOL CALLBACK EnumSymbolsCallback(PSYMBOL_INFOW symInfo, ULONG symbolSize, PVOID userContext) {
    (void)symbolSize;
    EnumContext* ctx = static_cast<EnumContext*>(userContext);

    if (symInfo == nullptr || symInfo->Name == nullptr || symInfo->Name[0] == L'\0') {
        return TRUE;
    }

    ctx->matched++;

    DWORD64 rva = 0;
    if (symInfo->ModBase != 0) {
        rva = symInfo->Address - symInfo->ModBase;
    } else if (ctx->modBase != 0) {
        rva = symInfo->Address - ctx->modBase;
    } else {
        rva = symInfo->Address;
    }

    char nameUtf8[MAX_SYM_NAME + 1] = {};
    const int converted = WideCharToMultiByte(
        CP_UTF8, WC_ERR_INVALID_CHARS, symInfo->Name, -1,
        nameUtf8, sizeof(nameUtf8), nullptr, nullptr);

    if (converted > 0) {
        printf("%016llX\t%s\n", rva, nameUtf8);
    } else {
        wprintf(L"%016llX\t%s\n", rva, symInfo->Name);
    }

    return TRUE;
}

} // namespace

int wmain(int argc, wchar_t* argv[]) {
    if (argc < 3) {
        fwprintf(stderr, L"usage: symdump.exe <module-path> <wildcard-mask>\n");
        fwprintf(stderr, L"example: symdump.exe C:\\Windows\\explorer.exe \"CTaskBand::*\"\n");
        return 1;
    }

    const wchar_t* modulePath = argv[1];
    const wchar_t* mask = argv[2];

    SymSetOptions(kSymOptions);

    const std::wstring searchPath = GetSymbolSearchPath();
    fwprintf(stderr, L"[symdump] symbol path: %s\n", searchPath.c_str());
    fwprintf(stderr, L"[symdump] loading module: %s\n", modulePath);
    fwprintf(stderr, L"[symdump] mask: %s\n", mask);

    HANDLE hProcess = GetCurrentProcess();
    if (!SymInitializeW(hProcess, searchPath.c_str(), FALSE)) {
        const DWORD err = GetLastError();
        fwprintf(stderr, L"[symdump] SymInitializeW failed: %lu\n", err);
        return 1;
    }

    DWORD64 base = SymLoadModuleExW(
        hProcess,
        nullptr,
        modulePath,
        nullptr,
        0,
        0,
        nullptr,
        0);

    if (base == 0) {
        const DWORD err = GetLastError();
        fwprintf(stderr, L"[symdump] SymLoadModuleExW failed: %lu\n", err);
        SymCleanup(hProcess);
        return 1;
    }

    fwprintf(stderr, L"[symdump] module loaded at base 0x%llX, enumerating...\n", base);

    EnumContext ctx = { base, 0 };
    if (!SymEnumSymbolsW(hProcess, base, mask, EnumSymbolsCallback, &ctx)) {
        const DWORD err = GetLastError();
        fwprintf(stderr, L"[symdump] SymEnumSymbolsW failed: %lu\n", err);
        SymUnloadModule64(hProcess, base);
        SymCleanup(hProcess);
        return 1;
    }

    fwprintf(stderr, L"[symdump] matched symbols: %lu\n", ctx.matched);

    SymUnloadModule64(hProcess, base);
    SymCleanup(hProcess);
    return 0;
}
