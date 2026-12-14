#include "SearchProvider.h"

#include <algorithm>
#include <filesystem>
#include <mutex>
#include <shared_mutex>
#include <string_view>
#include <vector>

#include <windows.h>
#include <shlobj.h>

namespace copysab {

namespace {

constexpr int kScoreExact = 100;
constexpr int kScorePrefix = 80;
constexpr int kScoreSubstring = 60;
constexpr int kScoreSubsequence = 40;

// Locale-independent Unicode uppercase conversion using CharUpperBuffW.
// This is used for all query/name comparisons so scoring is case-insensitive.
std::wstring ToUpper(std::wstring_view input) {
    std::wstring result(input);
    if (!result.empty()) {
        CharUpperBuffW(result.data(), static_cast<DWORD>(result.size()));
    }
    return result;
}

// Pure scoring function. Higher score means a stronger match.
int ScoreMatch(std::wstring_view queryUpper, std::wstring_view nameUpper) {
    if (queryUpper.empty()) {
        return 0;
    }

    // Exact match (case-insensitive, ordinal after ToUpper folding).
    if (queryUpper == nameUpper) {
        return kScoreExact;
    }

    // Prefix match.
    if (nameUpper.starts_with(queryUpper)) {
        return kScorePrefix;
    }

    // Substring match.
    if (nameUpper.find(queryUpper) != std::wstring::npos) {
        return kScoreSubstring;
    }

    // Subsequence match: every character of the query appears in order.
    size_t queryIndex = 0;
    for (size_t nameIndex = 0; nameIndex < nameUpper.size() && queryIndex < queryUpper.size(); ++nameIndex) {
        if (nameUpper[nameIndex] == queryUpper[queryIndex]) {
            ++queryIndex;
        }
    }

    if (queryIndex == queryUpper.size()) {
        return kScoreSubsequence;
    }

    return 0;
}

bool IsSupportedExtension(std::wstring_view extensionUpper) {
    return extensionUpper == L".LNK" || extensionUpper == L".EXE";
}

void CollectEntries(const std::wstring& root, std::vector<SearchResult>& out) {
    std::error_code ec;
    std::filesystem::recursive_directory_iterator iter(
        root, std::filesystem::directory_options::skip_permission_denied, ec);
    if (ec) {
        return;
    }

    for (; iter != std::filesystem::recursive_directory_iterator(); iter.increment(ec)) {
        if (ec) {
            ec.clear();
            continue;
        }

        const auto& entry = *iter;
        if (!entry.is_regular_file(ec)) {
            if (ec) {
                ec.clear();
            }
            continue;
        }

        const std::filesystem::path filePath = entry.path();
        const std::wstring extension = ToUpper(filePath.extension().wstring());
        if (!IsSupportedExtension(extension)) {
            continue;
        }

        SearchResult result;
        result.name = filePath.stem().wstring();
        result.path = filePath.wstring();
        result.score = 0;
        out.push_back(std::move(result));
    }
}

} // namespace

SearchProvider::SearchProvider() : index_(std::make_shared<Index>()) {
}

SearchProvider::~SearchProvider() = default;

void SearchProvider::BuildIndex(const std::vector<std::wstring>& roots) {
    auto newIndex = std::make_shared<Index>();

    for (const auto& root : roots) {
        CollectEntries(root, *newIndex);
    }

    std::unique_lock lock(mutex_);
    index_ = std::move(newIndex);
}

std::vector<SearchResult> SearchProvider::Query(const std::wstring& text, size_t maxResults) const {
    std::shared_ptr<const Index> snapshot;
    {
        std::shared_lock lock(mutex_);
        snapshot = index_;
    }

    std::vector<SearchResult> results;
    if (text.empty() || maxResults == 0) {
        return results;
    }

    const std::wstring queryUpper = ToUpper(text);

    for (const auto& entry : *snapshot) {
        const std::wstring nameUpper = ToUpper(entry.name);
        const int score = ScoreMatch(queryUpper, nameUpper);
        if (score > 0) {
            SearchResult matched = entry;
            matched.score = score;
            results.push_back(std::move(matched));
        }
    }

    std::sort(results.begin(), results.end(), [](const SearchResult& a, const SearchResult& b) {
        if (a.score != b.score) {
            return a.score > b.score;
        }
        return a.name < b.name;
    });

    if (results.size() > maxResults) {
        results.resize(maxResults);
    }

    return results;
}

std::vector<std::wstring> DefaultSearchRoots() {
    std::vector<std::wstring> roots;
    wchar_t path[MAX_PATH];

    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_PROGRAMS, nullptr, SHGFP_TYPE_CURRENT, path))) {
        roots.emplace_back(path);
    }

    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_COMMON_PROGRAMS, nullptr, SHGFP_TYPE_CURRENT, path))) {
        roots.emplace_back(path);
    }

    return roots;
}

} // namespace copysab
