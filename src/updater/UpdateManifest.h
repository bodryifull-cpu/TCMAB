#pragma once

#include <optional>
#include <string>

namespace copysab {

struct UpdateManifest {
    std::string version;
    std::string url;
    std::string sha256;
    std::string channel;
};

std::optional<UpdateManifest> ParseManifest(const std::string& json);

} // namespace copysab
