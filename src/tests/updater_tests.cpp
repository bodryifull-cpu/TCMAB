#include <gtest/gtest.h>

#include "VersionCompare.h"
#include "UpdateManifest.h"
#include "UpdateDownloader.h"

#include <windows.h>
#include <bcrypt.h>

#include <cctype>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <vector>

namespace copysab {
namespace tests {

namespace {

std::vector<uint8_t> ComputeSha256(const std::wstring& path) {
    BCRYPT_ALG_HANDLE algHandle = nullptr;
    EXPECT_TRUE(BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&algHandle, BCRYPT_SHA256_ALGORITHM, nullptr, 0)));

    DWORD objectLength = 0;
    DWORD resultLength = 0;
    EXPECT_TRUE(BCRYPT_SUCCESS(BCryptGetProperty(algHandle, BCRYPT_OBJECT_LENGTH,
                                                  reinterpret_cast<PUCHAR>(&objectLength),
                                                  sizeof(objectLength), &resultLength, 0)));

    DWORD hashLength = 0;
    EXPECT_TRUE(BCRYPT_SUCCESS(BCryptGetProperty(algHandle, BCRYPT_HASH_LENGTH,
                                                  reinterpret_cast<PUCHAR>(&hashLength),
                                                  sizeof(hashLength), &resultLength, 0)));

    std::vector<uint8_t> hashObject(objectLength);
    BCRYPT_HASH_HANDLE hashHandle = nullptr;
    EXPECT_TRUE(BCRYPT_SUCCESS(BCryptCreateHash(algHandle, &hashHandle,
                                                 hashObject.data(), objectLength,
                                                 nullptr, 0, 0)));

    std::ifstream file(path, std::ios::binary);
    EXPECT_TRUE(file.is_open());

    std::vector<uint8_t> buffer(64 * 1024);
    while (file.good()) {
        file.read(reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(buffer.size()));
        const auto read = static_cast<DWORD>(file.gcount());
        if (read > 0) {
            EXPECT_TRUE(BCRYPT_SUCCESS(BCryptHashData(hashHandle, buffer.data(), read, 0)));
        }
    }

    std::vector<uint8_t> hash(hashLength);
    EXPECT_TRUE(BCRYPT_SUCCESS(BCryptFinishHash(hashHandle, hash.data(), hashLength, 0)));

    BCryptDestroyHash(hashHandle);
    BCryptCloseAlgorithmProvider(algHandle, 0);

    return hash;
}

std::wstring MakeTempFilePath() {
    wchar_t tempDir[MAX_PATH]{};
    EXPECT_GT(GetTempPath2W(static_cast<DWORD>(std::size(tempDir)), tempDir), 0u);

    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> dist(0, 999999);
    return std::wstring(tempDir) + L"copysab_updater_test_" + std::to_wstring(dist(gen)) + L".tmp";
}

void WriteFileUtf8(const std::wstring& path, const std::string& data) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    ASSERT_TRUE(file.is_open());
    file.write(data.data(), static_cast<std::streamsize>(data.size()));
    ASSERT_TRUE(file.good());
}

} // namespace

TEST(VersionCompare, ParsesValidVersions) {
    const auto v1 = ParseVersion("0.0.0");
    ASSERT_TRUE(v1.has_value());
    EXPECT_EQ(v1->major, 0);
    EXPECT_EQ(v1->minor, 0);
    EXPECT_EQ(v1->patch, 0);

    const auto v2 = ParseVersion("1.2.3");
    ASSERT_TRUE(v2.has_value());
    EXPECT_EQ(v2->major, 1);
    EXPECT_EQ(v2->minor, 2);
    EXPECT_EQ(v2->patch, 3);

    const auto v3 = ParseVersion("10.20.30");
    ASSERT_TRUE(v3.has_value());
    EXPECT_EQ(v3->major, 10);
    EXPECT_EQ(v3->minor, 20);
    EXPECT_EQ(v3->patch, 30);
}

TEST(VersionCompare, RejectsInvalidVersions) {
    EXPECT_FALSE(ParseVersion("").has_value());
    EXPECT_FALSE(ParseVersion("1").has_value());
    EXPECT_FALSE(ParseVersion("1.2").has_value());
    EXPECT_FALSE(ParseVersion("1.2.3.4").has_value());
    EXPECT_FALSE(ParseVersion("abc").has_value());
    EXPECT_FALSE(ParseVersion("1.2.3-rc").has_value());
    EXPECT_FALSE(ParseVersion("1.2.03").has_value());
    EXPECT_FALSE(ParseVersion("01.2.3").has_value());
    EXPECT_FALSE(ParseVersion("1.a.3").has_value());
    EXPECT_FALSE(ParseVersion("-1.2.3").has_value());
}

TEST(VersionCompare, ComparesAllDirections) {
    const auto a = ParseVersion("1.2.3").value();
    const auto b = ParseVersion("1.2.4").value();
    const auto c = ParseVersion("1.3.0").value();
    const auto d = ParseVersion("2.0.0").value();
    const auto e = ParseVersion("1.2.3").value();

    EXPECT_EQ(CompareVersions(a, e), 0);
    EXPECT_LT(CompareVersions(a, b), 0);
    EXPECT_GT(CompareVersions(b, a), 0);
    EXPECT_LT(CompareVersions(a, c), 0);
    EXPECT_LT(CompareVersions(c, d), 0);
    EXPECT_GT(CompareVersions(d, a), 0);
}

TEST(UpdateManifest, ParsesValidStableManifest) {
    constexpr const char* json = R"({
        "version": "1.2.3",
        "url": "https://example.com/update.msi",
        "sha256": "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f",
        "channel": "stable"
    })";

    const auto manifest = ParseManifest(json);
    ASSERT_TRUE(manifest.has_value());
    EXPECT_EQ(manifest->version, "1.2.3");
    EXPECT_EQ(manifest->url, "https://example.com/update.msi");
    EXPECT_EQ(manifest->sha256, "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f");
    EXPECT_EQ(manifest->channel, "stable");
}

TEST(UpdateManifest, ParsesValidBetaManifest) {
    constexpr const char* json = R"({
        "version": "2.0.0",
        "url": "https://example.com/beta.msi",
        "sha256": "abcdef0123456789abcdef0123456789abcdef0123456789abcdef0123456789",
        "channel": "beta"
    })";

    const auto manifest = ParseManifest(json);
    ASSERT_TRUE(manifest.has_value());
    EXPECT_EQ(manifest->channel, "beta");
}

TEST(UpdateManifest, RejectsMissingFields) {
    EXPECT_FALSE(ParseManifest(R"({"version":"1.2.3"})").has_value());
    EXPECT_FALSE(ParseManifest(R"({"url":"https://example.com/x.msi"})").has_value());
    EXPECT_FALSE(ParseManifest(R"({"sha256":"abcdef0123456789abcdef0123456789abcdef0123456789abcdef0123456789"})").has_value());
    EXPECT_FALSE(ParseManifest(R"({"channel":"stable"})").has_value());
}

TEST(UpdateManifest, RejectsBrokenJson) {
    EXPECT_FALSE(ParseManifest("{not json").has_value());
    EXPECT_FALSE(ParseManifest("}").has_value());
}

TEST(UpdateManifest, RejectsHttpUrl) {
    constexpr const char* json = R"({
        "version": "1.2.3",
        "url": "http://example.com/update.msi",
        "sha256": "abcdef0123456789abcdef0123456789abcdef0123456789abcdef0123456789",
        "channel": "stable"
    })";
    EXPECT_FALSE(ParseManifest(json).has_value());
}

TEST(UpdateManifest, RejectsBadSha256) {
    constexpr const char* json = R"({
        "version": "1.2.3",
        "url": "https://example.com/update.msi",
        "sha256": "not-a-hash",
        "channel": "stable"
    })";
    EXPECT_FALSE(ParseManifest(json).has_value());
}

TEST(UpdateManifest, RejectsBadChannel) {
    constexpr const char* json = R"({
        "version": "1.2.3",
        "url": "https://example.com/update.msi",
        "sha256": "abcdef0123456789abcdef0123456789abcdef0123456789abcdef0123456789",
        "channel": "alpha"
    })";
    EXPECT_FALSE(ParseManifest(json).has_value());
}

TEST(UpdateManifest, RejectsInvalidVersion) {
    constexpr const char* json = R"({
        "version": "1.2",
        "url": "https://example.com/update.msi",
        "sha256": "abcdef0123456789abcdef0123456789abcdef0123456789abcdef0123456789",
        "channel": "stable"
    })";
    EXPECT_FALSE(ParseManifest(json).has_value());
}

TEST(HexHelpers, RoundTrip) {
    const std::vector<uint8_t> data = {0x00, 0x0F, 0xF0, 0xFF, 0xAB, 0xCD};
    const std::string hex = HexEncode(data);
    EXPECT_EQ(hex, "000ff0ffabcd");

    const auto decoded = HexDecode(hex);
    ASSERT_TRUE(decoded.has_value());
    EXPECT_EQ(*decoded, data);
}

TEST(HexHelpers, DecodeRejectsOddLength) {
    EXPECT_FALSE(HexDecode("abc").has_value());
}

TEST(HexHelpers, DecodeRejectsNonHex) {
    EXPECT_FALSE(HexDecode("ghij").has_value());
}

TEST(VerifySha256, MatchesKnownFileHash) {
    const std::wstring path = MakeTempFilePath();
    const std::string content = "Hello, CopySAB updater!";
    WriteFileUtf8(path, content);

    const auto hash = ComputeSha256(path);
    const std::string expected = HexEncode(hash);

    EXPECT_TRUE(VerifySha256(path, expected));

    std::error_code ec;
    std::filesystem::remove(path, ec);
}

TEST(VerifySha256, RejectsTamperedFile) {
    const std::wstring path = MakeTempFilePath();
    WriteFileUtf8(path, "original content");

    const auto hash = ComputeSha256(path);
    const std::string expected = HexEncode(hash);

    EXPECT_TRUE(VerifySha256(path, expected));

    WriteFileUtf8(path, "tampered content");
    EXPECT_FALSE(VerifySha256(path, expected));

    std::error_code ec;
    std::filesystem::remove(path, ec);
}

TEST(VerifySha256, RejectsInvalidExpectedHex) {
    const std::wstring path = MakeTempFilePath();
    WriteFileUtf8(path, "x");

    EXPECT_FALSE(VerifySha256(path, "too-short"));
    EXPECT_FALSE(VerifySha256(path, "zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz"));

    std::error_code ec;
    std::filesystem::remove(path, ec);
}

} // namespace tests
} // namespace copysab
