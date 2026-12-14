#pragma once

#include <optional>
#include <string>

namespace copysab {

struct SemVer {
    int major = 0;
    int minor = 0;
    int patch = 0;
};

std::optional<SemVer> ParseVersion(const std::string& version);
int CompareVersions(const SemVer& lhs, const SemVer& rhs);

} // namespace copysab
