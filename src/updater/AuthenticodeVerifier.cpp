#include "AuthenticodeVerifier.h"

#include <windows.h>
#include <wincrypt.h>
#include <wintrust.h>
#include <softpub.h>

#include <cctype>
#include <iomanip>
#include <sstream>
#include <vector>

namespace copysab {

namespace {

constexpr DWORD kSha1HashBytes = 20;

std::string HexEncode(const std::vector<BYTE>& data) {
    std::ostringstream stream;
    stream << std::hex << std::setfill('0');
    for (const BYTE b : data) {
        stream << std::setw(2) << static_cast<int>(b);
    }
    return stream.str();
}

void CloseWinTrustState(WINTRUST_DATA& trustData, GUID& action) {
    trustData.dwStateAction = WTD_STATEACTION_CLOSE;
    WinVerifyTrust(static_cast<HWND>(INVALID_HANDLE_VALUE), &action, &trustData);
}

} // namespace

std::string NormalizeThumbprint(const std::string& thumbprint) {
    std::string out;
    out.reserve(thumbprint.size());
    for (const char c : thumbprint) {
        if (std::isxdigit(static_cast<unsigned char>(c))) {
            out += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
    }
    return out;
}

bool ThumbprintMatchesAllowList(
    const std::string& actualThumbprint,
    const std::vector<std::string>& allowedThumbprints) {
    if (allowedThumbprints.empty()) {
        return true;
    }

    const std::string normalizedActual = NormalizeThumbprint(actualThumbprint);
    if (normalizedActual.size() != kSha1HashBytes * 2) {
        return false;
    }

    for (const std::string& allowed : allowedThumbprints) {
        if (normalizedActual == NormalizeThumbprint(allowed)) {
            return true;
        }
    }
    return false;
}

AuthenticodeVerificationResult VerifyAuthenticodeSignature(
    const std::wstring& filePath,
    const std::vector<std::string>& allowedThumbprints) {
    AuthenticodeVerificationResult result;

    if (filePath.empty()) {
        result.error = L"Signature verification failed: empty file path";
        return result;
    }

    const DWORD attributes = GetFileAttributesW(filePath.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES) {
        result.error = L"Signature verification failed: file not found";
        return result;
    }

    WINTRUST_FILE_INFO fileInfo{};
    fileInfo.cbStruct = sizeof(fileInfo);
    fileInfo.pcwszFilePath = filePath.c_str();
    fileInfo.hFile = nullptr;
    fileInfo.pgKnownSubject = nullptr;

    GUID action = WINTRUST_ACTION_GENERIC_VERIFY_V2;

    WINTRUST_DATA trustData{};
    trustData.cbStruct = sizeof(trustData);
    trustData.pPolicyCallbackData = nullptr;
    trustData.pSIPClientData = nullptr;
    trustData.dwUIChoice = WTD_UI_NONE;
    trustData.fdwRevocationChecks = WTD_REVOKE_NONE;
    trustData.dwUnionChoice = WTD_CHOICE_FILE;
    trustData.pFile = &fileInfo;
    trustData.dwStateAction = WTD_STATEACTION_VERIFY;
    trustData.hWVTStateData = nullptr;
    trustData.pwszURLReference = nullptr;
    trustData.dwProvFlags = 0;
    trustData.dwUIContext = 0;

    const LONG verifyStatus = WinVerifyTrust(
        static_cast<HWND>(INVALID_HANDLE_VALUE), &action, &trustData);

    if (verifyStatus != ERROR_SUCCESS) {
        CloseWinTrustState(trustData, action);
        result.error = L"Signature verification failed: WinVerifyTrust returned " +
                       std::to_wstring(verifyStatus);
        return result;
    }

    CRYPT_PROVIDER_DATA* provData =
        WTHelperProvDataFromStateData(trustData.hWVTStateData);
    if (provData == nullptr || provData->csSigners == 0) {
        CloseWinTrustState(trustData, action);
        result.error = L"Signature verification failed: no signer data";
        return result;
    }

    CRYPT_PROVIDER_SGNR* signer =
        WTHelperGetProvSignerFromChain(provData, 0, FALSE, 0);
    if (signer == nullptr) {
        CloseWinTrustState(trustData, action);
        result.error = L"Signature verification failed: signer chain missing";
        return result;
    }

    CRYPT_PROVIDER_CERT* provCert = WTHelperGetProvCertFromChain(signer, 0);
    if (provCert == nullptr || provCert->pCert == nullptr) {
        CloseWinTrustState(trustData, action);
        result.error = L"Signature verification failed: certificate missing";
        return result;
    }

    PCCERT_CONTEXT certContext = provCert->pCert;
    DWORD hashSize = 0;
    if (!CertGetCertificateContextProperty(
            certContext, CERT_SHA1_HASH_PROP_ID, nullptr, &hashSize)) {
        CloseWinTrustState(trustData, action);
        result.error = L"Signature verification failed: cannot query thumbprint size";
        return result;
    }

    std::vector<BYTE> hash(hashSize);
    if (!CertGetCertificateContextProperty(
            certContext, CERT_SHA1_HASH_PROP_ID, hash.data(), &hashSize)) {
        CloseWinTrustState(trustData, action);
        result.error = L"Signature verification failed: cannot read thumbprint";
        return result;
    }

    result.thumbprint = HexEncode(hash);

    if (!ThumbprintMatchesAllowList(result.thumbprint, allowedThumbprints)) {
        CloseWinTrustState(trustData, action);
        result.error = L"Signature verification failed: thumbprint not in allow-list";
        return result;
    }

    CloseWinTrustState(trustData, action);
    result.success = true;
    return result;
}

} // namespace copysab
