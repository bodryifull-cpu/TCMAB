#include "VersionCompare.h"

#include <cctype>
#include <climits>
#include <string>

namespace copysab {

namespace {

bool ParseComponent(const std::string& version, size_t& pos, int& out) {
    if (pos >= version.size() || !std::isdigit(static_cast<unsigned char>(version[pos]))) {
        return false;
    }

    if (version[pos] == '0' && pos + 1 < version.size() &&
        std::isdigit(static_cast<unsigned char>(version[pos + 1]))) {
        return false;
    }

    int value = 0;
    while (pos < version.size() && std::isdigit(static_cast<unsigned char>(version[pos]))) {
        const int digit = version[pos] - '0';
        if (value > INT_MAX / 10 || (value == INT_MAX / 10 && digit > INT_MAX % 10)) {
            return false;
        }
        value = value * 10 + digit;
        ++pos;
    }

    out = value;
    return true;
}

} // namespace

std::optional<SemVer> ParseVersion(const std::string& version) {
    if (version.empty()) {
        return std::nullopt;
    }

    size_t pos = 0;
    int major = 0;
    int minor = 0;
    int patch = 0;

    if (!ParseComponent(version, pos, major)) {
        return std::nullopt;
    }
    if (pos >= version.size() || version[pos] != '.') {
        return std::nullopt;
    }
    ++pos;
    if (!ParseComponent(version, pos, minor)) {
        return std::nullopt;
    }
    if (pos >= version.size() || version[pos] != '.') {
        return std::nullopt;
    }
    ++pos;
    if (!ParseComponent(version, pos, patch)) {
        return std::nullopt;
    }
    if (pos != version.size()) {
        return std::nullopt;
    }

    return SemVer{major, minor, patch};
}

int CompareVersions(const SemVer& lhs, const SemVer& rhs) {
    if (lhs.major != rhs.major) {
        return lhs.major < rhs.major ? -1 : 1;
    }
    if (lhs.minor != rhs.minor) {
        return lhs.minor < rhs.minor ? -1 : 1;
    }
    if (lhs.patch != rhs.patch) {
        return lhs.patch < rhs.patch ? -1 : 1;
    }
    return 0;
}

} // namespace copysab
