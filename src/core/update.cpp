#include "core/update.h"

#include <cctype>
#include <vector>

namespace f4 {
namespace {

std::vector<long long> VersionParts(std::string_view text) {
  std::vector<long long> parts;
  if (!text.empty() && (text.front() == 'v' || text.front() == 'V')) text.remove_prefix(1);
  long long value = 0;
  bool digits = false;
  for (char c : text) {
    if (c >= '0' && c <= '9') {
      value = value * 10 + (c - '0');
      digits = true;
    } else if (c == '.') {
      parts.push_back(digits ? value : 0);
      value = 0;
      digits = false;
    } else if (c == '-' || c == '+') {
      break;  // pre-release/build suffix is ignored for ordering
    } else {
      return {};  // not a version
    }
  }
  parts.push_back(digits ? value : 0);
  return parts;
}

}  // namespace

bool IsNewerVersion(std::string_view current, std::string_view candidate) {
  const std::vector<long long> a = VersionParts(current);
  const std::vector<long long> b = VersionParts(candidate);
  if (a.empty() || b.empty()) return false;
  const size_t count = a.size() > b.size() ? a.size() : b.size();
  for (size_t i = 0; i < count; ++i) {
    const long long left = i < a.size() ? a[i] : 0;
    const long long right = i < b.size() ? b[i] : 0;
    if (right != left) return right > left;
  }
  return false;
}

std::string ExtractJsonString(std::string_view json, std::string_view key) {
  const std::string needle = "\"" + std::string(key) + "\"";
  size_t pos = json.find(needle);
  if (pos == std::string_view::npos) return {};
  pos += needle.size();
  while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\t' || json[pos] == '\n')) ++pos;
  if (pos >= json.size() || json[pos] != ':') return {};
  ++pos;
  while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\t' || json[pos] == '\n')) ++pos;
  if (pos >= json.size() || json[pos] != '"') return {};
  ++pos;

  std::string out;
  while (pos < json.size() && json[pos] != '"') {
    if (json[pos] == '\\' && pos + 1 < json.size()) {
      out.push_back(json[pos + 1]);
      pos += 2;
      continue;
    }
    out.push_back(json[pos]);
    ++pos;
  }
  return out;
}

}  // namespace f4
