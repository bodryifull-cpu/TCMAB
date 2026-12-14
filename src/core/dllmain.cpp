#include <windows.h>

#include "CopySAB.h"

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID lpReserved) {
    switch (reason) {
    case DLL_PROCESS_ATTACH:
        // Defer heavy initialization to the exported StartHook called by the loader.
        DisableThreadLibraryCalls(hModule);
        break;
    case DLL_PROCESS_DETACH:
        // lpReserved is nullptr for a clean unload and non-null on process termination.
        if (lpReserved == nullptr) {
            copysab::StopHook();
        }
        break;
    }
    return TRUE;
}
