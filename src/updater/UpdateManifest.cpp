#include "UpdateManifest.h"

#include "VersionCompare.h"

#include <cctype>
#include <string>

namespace copysab {

namespace {

bool IsValidHex64(const std::string& value) {
    if (value.size() != 64) {
        return false;
    }
    for (const char c : value) {
        if (!std::isxdigit(static_cast<unsigned char>(c))) {
            return false;
        }
    }
    return true;
}

bool IsHttpsUrl(const std::string& value) {
    if (value.size() < 8) {
        return false;
    }
    return (value[0] == 'h' || value[0] == 'H') &&
           (value[1] == 't' || value[1] == 'T') &&
           (value[2] == 't' || value[2] == 'T') &&
           (value[3] == 'p' || value[3] == 'P') &&
           (value[4] == 's' || value[4] == 'S') &&
           value[5] == ':' && value[6] == '/' && value[7] == '/';
}

// Extract a top-level string value for the given key. Handles simple escape
// sequences inside the string.
std::optional<std::string> ExtractStringValue(const std::string& json, const std::string& key) {
    const std::string pattern = "\"" + key + "\"";
    size_t pos = json.find(pattern);
    if (pos == std::string::npos) {
        return std::nullopt;
    }
    pos += pattern.size();
    while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) {
        ++pos;
    }
    if (pos >= json.size() || json[pos] != ':') {
        return std::nullopt;
    }
    ++pos;
    while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) {
        ++pos;
    }
    if (pos >= json.size() || json[pos] != '"') {
        return std::nullopt;
    }
    ++pos;

    std::string value;
    while (pos < json.size() && json[pos] != '"') {
        if (json[pos] == '\\' && pos + 1 < json.size()) {
            const char escaped = json[pos + 1];
            if (escaped == '"' || escaped == '\\' || escaped == '/') {
                value += escaped;
            } else if (escaped == 'n') {
                value += '\n';
            } else if (escaped == 'r') {
                value += '\r';
            } else if (escaped == 't') {
                value += '\t';
            } else {
                value += escaped;
            }
            pos += 2;
        } else {
            value += json[pos];
            ++pos;
        }
    }
    if (pos >= json.size() || json[pos] != '"') {
        return std::nullopt;
    }
    return value;
}

} // namespace

std::optional<UpdateManifest> ParseManifest(const std::string& json) {
    const auto version = ExtractStringValue(json, "version");
    const auto url = ExtractStringValue(json, "url");
    const auto sha256 = ExtractStringValue(json, "sha256");
    const auto channel = ExtractStringValue(json, "channel");

    if (!version || !url || !sha256 || !channel) {
        return std::nullopt;
    }

    if (!ParseVersion(*version)) {
        return std::nullopt;
    }
    if (!IsHttpsUrl(*url)) {
        return std::nullopt;
    }
    if (!IsValidHex64(*sha256)) {
        return std::nullopt;
    }
    if (*channel != "stable" && *channel != "beta") {
        return std::nullopt;
    }

    UpdateManifest manifest;
    manifest.version = *version;
    manifest.url = *url;
    manifest.sha256 = *sha256;
    manifest.channel = *channel;
    return manifest;
}

} // namespace copysab
