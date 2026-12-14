#pragma once

#include <string>
#include <vector>

namespace copysab {

struct AuthenticodeVerificationResult {
    bool success = false;
    std::wstring error;
    std::string thumbprint;
};

// Normalizes a thumbprint string: keeps only hex digits and lower-cases them.
std::string NormalizeThumbprint(const std::string& thumbprint);

// Returns true when |actualThumbprint| matches one of the allowed thumbprints.
// An empty |allowedThumbprints| skips the pin and always returns true.
bool ThumbprintMatchesAllowList(
    const std::string& actualThumbprint,
    const std::vector<std::string>& allowedThumbprints);

// Verifies the Authenticode signature of a file using WinVerifyTrust with
// WINTRUST_ACTION_GENERIC_VERIFY_V2. When allowedThumbprints is non-empty,
// the signer's certificate SHA-1 thumbprint must match one of the entries
// (case-insensitive, whitespace ignored). An empty allow-list skips the
// thumbprint pin in this MVP but still requires a valid trusted signature.
AuthenticodeVerificationResult VerifyAuthenticodeSignature(
    const std::wstring& filePath,
    const std::vector<std::string>& allowedThumbprints = {});

} // namespace copysab
