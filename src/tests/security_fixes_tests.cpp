#include <gtest/gtest.h>

#include "AuthenticodeVerifier.h"
#include "PathValidation.h"
#include "PipeServer.h"

#include <windows.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

namespace copysab {
namespace tests {

namespace {

std::wstring MakeTempFilePath() {
    wchar_t tempDir[MAX_PATH]{};
    EXPECT_GT(GetTempPath2W(static_cast<DWORD>(std::size(tempDir)), tempDir), 0u);

    wchar_t fileName[MAX_PATH]{};
    EXPECT_NE(GetTempFileNameW(tempDir, L"cpsb", 0, fileName), 0u);
    return fileName;
}

void WriteFileUtf8(const std::wstring& path, const std::string& data) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    ASSERT_TRUE(file.is_open());
    file.write(data.data(), static_cast<std::streamsize>(data.size()));
    ASSERT_TRUE(file.good());
}

} // namespace

TEST(PathValidation, AcceptsDllInTrustedDirectory) {
    const std::vector<std::wstring> trusted = {L"C:\\Program Files\\CopySAB"};
    EXPECT_TRUE(IsTrustedDllPath(L"C:\\Program Files\\CopySAB\\CopySAB.dll", trusted));
}

TEST(PathValidation, AcceptsDifferentCase) {
    const std::vector<std::wstring> trusted = {L"C:\\Program Files\\CopySAB"};
    EXPECT_TRUE(IsTrustedDllPath(L"c:\\program files\\copysab\\CopySAB.dll", trusted));
}

TEST(PathValidation, RejectsPathOutsideTrustedRoot) {
    const std::vector<std::wstring> trusted = {L"C:\\Program Files\\CopySAB"};
    EXPECT_FALSE(IsTrustedDllPath(L"C:\\Windows\\Temp\\CopySAB.dll", trusted));
}

TEST(PathValidation, RejectsPathThatOnlyPrefixesRootName) {
    const std::vector<std::wstring> trusted = {L"C:\\Program Files\\CopySAB"};
    EXPECT_FALSE(IsTrustedDllPath(L"C:\\Program Files\\CopySAB-Other\\x.dll", trusted));
}

TEST(PathValidation, NormalizesRelativePaths) {
    const std::vector<std::wstring> trusted = {L"C:\\Program Files\\CopySAB"};
    EXPECT_TRUE(
        IsTrustedDllPath(L"C:\\Program Files\\CopySAB\\..\\CopySAB\\CopySAB.dll", trusted));
}

TEST(PipeFrameLimits, AcceptsSmallFrames) {
    EXPECT_TRUE(IsValidPipeFrameLength(1));
    EXPECT_TRUE(IsValidPipeFrameLength(65536));
}

TEST(PipeFrameLimits, RejectsZeroAndOversizedFrames) {
    EXPECT_FALSE(IsValidPipeFrameLength(0));
    EXPECT_FALSE(IsValidPipeFrameLength(kMaxPipeFrameSize + 1));
    EXPECT_FALSE(IsValidPipeFrameLength(DWORD(-1)));
}

TEST(AuthenticodeVerifier, UnsignedFileFailsVerification) {
    const std::wstring path = MakeTempFilePath();
    WriteFileUtf8(path, "unsigned test payload");

    const auto result = VerifyAuthenticodeSignature(path);
    EXPECT_FALSE(result.success);
    EXPECT_FALSE(result.error.empty());

    std::error_code ec;
    std::filesystem::remove(path, ec);
}

TEST(AuthenticodeVerifier, EmptyAllowListSkipsThumbprintPin) {
    EXPECT_TRUE(ThumbprintMatchesAllowList("abcdef0123456789abcdef0123456789abcdef01", {}));
}

TEST(AuthenticodeVerifier, ThumbprintAllowListMatchesCaseInsensitive) {
    constexpr const char* kThumbprint = "abcdef0123456789abcdef0123456789abcdef01";

    std::string upperWithSpaces = kThumbprint;
    for (char& c : upperWithSpaces) {
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
    upperWithSpaces.insert(upperWithSpaces.begin() + 2, ' ');

    EXPECT_TRUE(ThumbprintMatchesAllowList(kThumbprint, {upperWithSpaces}));
    EXPECT_FALSE(
        ThumbprintMatchesAllowList(kThumbprint, {"0000000000000000000000000000000000000000"}));
    EXPECT_FALSE(ThumbprintMatchesAllowList("not-a-thumbprint", {kThumbprint}));
}

} // namespace tests
} // namespace copysab
