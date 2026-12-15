#pragma once

#include "UpdateManifest.h"

#include <optional>
#include <string>

namespace tcmab {

std::optional<UpdateManifest> CheckForUpdate(
    const std::string& manifestUrl,
    const std::string& currentVersion,
    const std::string& channel);

} // namespace tcmab
