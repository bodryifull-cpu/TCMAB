// testhost: loads CopySAB.dll into THIS process and calls StartHook/StopHook.
// Lets us reproduce loader crashes without touching explorer.exe.
// Build: cl /MT /EHsc /W4 testhost.cpp
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>

int wmain(int argc, wchar_t* argv[]) {
    if (argc < 2) {
        wprintf(L"usage: testhost <path-to-CopySAB.dll>\n");
        return 1;
    }

    wprintf(L"[host] loading %s\n", argv[1]);
    HMODULE dll = LoadLibraryW(argv[1]);
    if (dll == nullptr) {
        wprintf(L"[host] LoadLibrary failed: %lu\n", GetLastError());
        return 1;
    }
    wprintf(L"[host] loaded at %p\n", static_cast<void*>(dll));

    auto startHook = reinterpret_cast<DWORD(WINAPI*)()>(GetProcAddress(dll, "StartHook"));
    auto stopHook = reinterpret_cast<DWORD(WINAPI*)()>(GetProcAddress(dll, "StopHook"));
    if (startHook == nullptr || stopHook == nullptr) {
        wprintf(L"[host] exports missing (StartHook=%p StopHook=%p)\n",
                reinterpret_cast<void*>(startHook), reinterpret_cast<void*>(stopHook));
        return 1;
    }

    wprintf(L"[host] calling StartHook...\n");
    const DWORD startResult = startHook();
    wprintf(L"[host] StartHook returned %lu\n", startResult);

    wprintf(L"[host] sleeping 5s...\n");
    Sleep(5000);

    wprintf(L"[host] calling StopHook...\n");
    const DWORD stopResult = stopHook();
    wprintf(L"[host] StopHook returned %lu\n", stopResult);

    wprintf(L"[host] unloading...\n");
    FreeLibrary(dll);
    wprintf(L"[host] done\n");
    return 0;
}
