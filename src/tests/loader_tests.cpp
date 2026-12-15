#include <gtest/gtest.h>

#include "AutorunCommand.h"

namespace tcmab {
namespace tests {

TEST(AutorunCommand, QuotesExeAndDllAndUsesWatch) {
    const std::wstring command =
        BuildAutorunCommand(L"C:\\Program Files\\TCMAB\\tcmab-loader.exe",
                            L"C:\\Program Files\\TCMAB\\TCMAB.dll");
    EXPECT_EQ(command,
              L"\"C:\\Program Files\\TCMAB\\tcmab-loader.exe\" watch "
              L"\"C:\\Program Files\\TCMAB\\TCMAB.dll\"");
}

TEST(AutorunCommand, PreservesSpacesInPaths) {
    const std::wstring command =
        BuildAutorunCommand(L"C:\\My Dir\\loader.exe", L"C:\\My Dir\\TCMAB.dll");
    EXPECT_EQ(command,
              L"\"C:\\My Dir\\loader.exe\" watch \"C:\\My Dir\\TCMAB.dll\"");
}

} // namespace tests
} // namespace tcmab
