#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace copysab {

bool Download(const std::string& url, const std::wstring& destPath);
bool VerifySha256(const std::wstring& filePath, const std::string& expectedHex);

std::string HexEncode(const std::vector<uint8_t>& data);
std::optional<std::vector<uint8_t>> HexDecode(const std::string& hex);

} // namespace copysab
