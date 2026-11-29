#pragma once
// Release checking without a JSON library: GitHub's release payload is flat enough for a
// key extractor, and version comparison is plain dotted integers.
#include <string>
#include <string_view>

namespace f4 {

// "1.0.5" vs "v1.1.0" -> true when candidate is strictly newer.
bool IsNewerVersion(std::string_view current, std::string_view candidate);

// First `"key":"value"` occurrence, with basic \" and \\ unescaping. Empty when absent.
std::string ExtractJsonString(std::string_view json, std::string_view key);

}  // namespace f4
