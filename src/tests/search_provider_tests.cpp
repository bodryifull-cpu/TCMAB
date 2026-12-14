#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>

#include "SearchProvider.h"

namespace copysab {

namespace {

class SearchProviderTest : public ::testing::Test {
protected:
    void SetUp() override {
        tempDir_ = std::filesystem::temp_directory_path() / L"copysab_search_test";
        std::filesystem::remove_all(tempDir_);
        std::filesystem::create_directories(tempDir_);
    }

    void TearDown() override {
        std::filesystem::remove_all(tempDir_);
    }

    void Touch(const std::wstring& relativePath) {
        const auto path = tempDir_ / relativePath;
        std::filesystem::create_directories(path.parent_path());
        std::ofstream file(path);
        file << '\n';
    }

    std::filesystem::path tempDir_;
};

} // namespace

TEST_F(SearchProviderTest, EmptyQueryReturnsNothing) {
    Touch(L"a.lnk");
    Touch(L"b.exe");

    SearchProvider provider;
    provider.BuildIndex({tempDir_.wstring()});

    const auto results = provider.Query(L"");
    EXPECT_TRUE(results.empty());
}

TEST_F(SearchProviderTest, ExactMatchScores100) {
    Touch(L"notepad.lnk");

    SearchProvider provider;
    provider.BuildIndex({tempDir_.wstring()});

    const auto results = provider.Query(L"notepad");
    ASSERT_EQ(results.size(), 1u);
    EXPECT_EQ(results[0].score, 100);
    EXPECT_EQ(results[0].name, L"notepad");
}

TEST_F(SearchProviderTest, PrefixMatchScores80) {
    Touch(L"notepad.lnk");

    SearchProvider provider;
    provider.BuildIndex({tempDir_.wstring()});

    const auto results = provider.Query(L"note");
    ASSERT_EQ(results.size(), 1u);
    EXPECT_EQ(results[0].score, 80);
}

TEST_F(SearchProviderTest, SubstringMatchScores60) {
    Touch(L"notepad.lnk");

    SearchProvider provider;
    provider.BuildIndex({tempDir_.wstring()});

    const auto results = provider.Query(L"pad");
    ASSERT_EQ(results.size(), 1u);
    EXPECT_EQ(results[0].score, 60);
}

TEST_F(SearchProviderTest, SubsequenceMatchScores40) {
    Touch(L"notepad.lnk");

    SearchProvider provider;
    provider.BuildIndex({tempDir_.wstring()});

    const auto results = provider.Query(L"ntpd");
    ASSERT_EQ(results.size(), 1u);
    EXPECT_EQ(results[0].score, 40);
}

TEST_F(SearchProviderTest, CaseInsensitiveMatch) {
    Touch(L"Notepad.lnk");

    SearchProvider provider;
    provider.BuildIndex({tempDir_.wstring()});

    const auto results = provider.Query(L"NOTEPAD");
    ASSERT_EQ(results.size(), 1u);
    EXPECT_EQ(results[0].score, 100);
}

TEST_F(SearchProviderTest, UnicodeNameMatch) {
    Touch(L"\u0411\u043b\u043e\u043a\u043d\u043e\u0442.lnk");

    SearchProvider provider;
    provider.BuildIndex({tempDir_.wstring()});

    const auto results = provider.Query(L"\u0431\u043b\u043e\u043a\u043d\u043e\u0442");
    ASSERT_EQ(results.size(), 1u);
    EXPECT_EQ(results[0].score, 100);
}

TEST_F(SearchProviderTest, MaxResultsLimitsOutput) {
    Touch(L"alpha.lnk");
    Touch(L"alphabet.lnk");
    Touch(L"alphabetic.lnk");
    Touch(L"alphanumeric.lnk");

    SearchProvider provider;
    provider.BuildIndex({tempDir_.wstring()});

    const auto results = provider.Query(L"alpha", 2);
    EXPECT_EQ(results.size(), 2u);
}

TEST_F(SearchProviderTest, SortsByScoreDescendingThenNameAscending) {
    Touch(L"abc.lnk");
    Touch(L"abcd.lnk");
    Touch(L"abcde.lnk");

    SearchProvider provider;
    provider.BuildIndex({tempDir_.wstring()});

    const auto results = provider.Query(L"abc", 10);
    ASSERT_EQ(results.size(), 3u);
    EXPECT_EQ(results[0].score, 100);
    EXPECT_EQ(results[1].score, 80);
    EXPECT_EQ(results[2].score, 80);

    EXPECT_EQ(results[1].name, L"abcd");
    EXPECT_EQ(results[2].name, L"abcde");
}

TEST_F(SearchProviderTest, ExeFilesAreIndexed) {
    Touch(L"program.exe");

    SearchProvider provider;
    provider.BuildIndex({tempDir_.wstring()});

    const auto results = provider.Query(L"program");
    ASSERT_EQ(results.size(), 1u);
    EXPECT_EQ(results[0].name, L"program");
}

TEST_F(SearchProviderTest, ZeroMaxResultsReturnsNothing) {
    Touch(L"visible.lnk");

    SearchProvider provider;
    provider.BuildIndex({tempDir_.wstring()});

    const auto results = provider.Query(L"visible", 0);
    EXPECT_TRUE(results.empty());
}

} // namespace copysab
