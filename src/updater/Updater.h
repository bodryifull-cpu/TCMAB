#pragma once

#include <string>
#include <vector>

namespace copysab {

enum class UpdateStatus {
    NoUpdate,
    UpdateReady,
    Downloaded,
    Installed,
    Error,
};

struct UpdateResult {
    UpdateStatus status = UpdateStatus::Error;
    std::wstring error;
};

struct UpdaterOptions {
    std::string currentVersion;
    std::string manifestUrl;
    std::string channel = "stable";
    std::wstring downloadDirectory;
    bool allowInstall = false;
    // When non-empty, the update package must be signed with a certificate
    // whose SHA-1 thumbprint matches one of these entries. An empty list
    // skips thumbprint pinning in this MVP but still requires a valid
    // Authenticode signature.
    std::vector<std::string> allowedThumbprints;
};

UpdateResult RunUpdateCycle(const UpdaterOptions& options);

} // namespace copysab
