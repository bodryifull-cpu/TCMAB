#include "AutorunCommand.h"

namespace tcmab {

std::wstring BuildAutorunCommand(const std::wstring& exePath, const std::wstring& dllPath) {
    std::wstring command = L"\"";
    command += exePath;
    command += L"\" watch \"";
    command += dllPath;
    command += L"\"";
    return command;
}

} // namespace tcmab
