#pragma once

namespace copysab {

// Enables the SeShutdownPrivilege for the current process token.
bool EnableShutdownPrivilege();

// Locks the workstation. Named with a trailing underscore to avoid colliding with the Win32 LockWorkStation import.
bool LockWorkstation_();

// Logs off the current interactive user.
bool LogOff();

// Puts the computer into sleep mode.
bool Sleep();

// Shuts down or restarts the local machine.
bool Shutdown(bool restart);

} // namespace copysab
