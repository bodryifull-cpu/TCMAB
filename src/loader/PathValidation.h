#pragma once

#include <string>
#include <vector>

namespace copysab {

// Returns true when |path| resides under one of the supplied trusted
// directories. All paths are normalized with GetFullPathNameW and compared
// case-insensitively. |trustedDirs| entries must be absolute directory paths.
bool IsTrustedDllPath(const std::wstring& path,
                      const std::vector<std::wstring>& trustedDirs);

// Builds the trusted directory list for the current loader process:
//   1. the directory containing the loader executable
//   2. %ProgramFiles%\CopySAB
std::vector<std::wstring> GetTrustedDllDirectories();

} // namespace copysab
