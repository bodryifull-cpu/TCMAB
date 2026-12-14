#pragma once

#include <windows.h>

namespace copysab {

extern "C" bool StartHook();

// Returns 0 on successful cooperative shutdown, or a non-zero error code if
// the worker thread could not be stopped in time. Callers must not unload the
// DLL when this returns non-zero.
extern "C" DWORD StopHook();

} // namespace copysab
