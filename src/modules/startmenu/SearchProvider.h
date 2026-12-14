#pragma once

#include <memory>
#include <shared_mutex>
#include <string>
#include <vector>

namespace copysab {

// Single indexed item that can be returned as a search result.
struct SearchResult {
    std::wstring name;
    std::wstring path;
    int score = 0;
};

// Thread-safe search index for Start Menu programs.
// BuildIndex rebuilds the index in the background without blocking readers;
// Query always operates on an immutable snapshot.
class SearchProvider {
public:
    SearchProvider();
    ~SearchProvider();

    SearchProvider(const SearchProvider&) = delete;
    SearchProvider& operator=(const SearchProvider&) = delete;

    // Recursively indexes .lnk and .exe files found under the given roots.
    // The previous index stays readable until the new one is swapped in.
    void BuildIndex(const std::vector<std::wstring>& roots);

    // Returns up to maxResults items whose file name (without extension)
    // matches the query. An empty query returns an empty result set.
    // Results are ordered by score (descending) and then by name.
    std::vector<SearchResult> Query(const std::wstring& text, size_t maxResults = 20) const;

private:
    using Index = std::vector<SearchResult>;

    std::shared_ptr<const Index> index_;
    mutable std::shared_mutex mutex_;
};

// Returns the per-user and common Start Menu\Programs directories.
std::vector<std::wstring> DefaultSearchRoots();

} // namespace copysab
