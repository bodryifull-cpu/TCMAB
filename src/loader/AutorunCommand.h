#pragma once

#include <string>

namespace tcmab {

// Builds the HKCU Run value command line that launches the loader in watch mode.
// |exePath| and |dllPath| must already be fully qualified; they are only quoted.
std::wstring BuildAutorunCommand(const std::wstring& exePath, const std::wstring& dllPath);

} // namespace tcmab
