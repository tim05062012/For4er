#include "core/steam.h"

#include <algorithm>
#include <cctype>

namespace f4 {
namespace {

bool IsSpace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

std::string UnescapeQuoted(std::string_view raw) {
  std::string out;
  out.reserve(raw.size());
  for (size_t i = 0; i < raw.size(); ++i) {
    if (raw[i] == '\\' && i + 1 < raw.size()) {
      out.push_back(raw[++i]);
    } else {
      out.push_back(raw[i]);
    }
  }
  return out;
}

// Reads a quoted string starting at or after `pos`; leaves `pos` after the closing quote.
bool ReadQuoted(std::string_view text, size_t* pos, std::string* out) {
  size_t i = *pos;
  while (i < text.size() && text[i] != '"') ++i;
  if (i >= text.size()) return false;
  const size_t start = ++i;
  while (i < text.size() && text[i] != '"') {
    if (text[i] == '\\') ++i;
    ++i;
  }
  if (i >= text.size()) return false;
  *out = UnescapeQuoted(text.substr(start, i - start));
  *pos = i + 1;
  return true;
}

// Finds the first `"key"` and returns its value.
bool ReadKeyValue(std::string_view text, std::string_view key, std::string* out) {
  const std::string needle = "\"" + std::string(key) + "\"";
  size_t pos = text.find(needle);
  if (pos == std::string_view::npos) return false;
  pos += needle.size();
  return ReadQuoted(text, &pos, out);
}

std::vector<std::string> Tokens(std::string_view text) {
  std::vector<std::string> out;
  std::string current;
  for (char c : text) {
    const unsigned char uc = static_cast<unsigned char>(c);
    if (std::isalnum(uc)) {
      current.push_back(static_cast<char>(std::tolower(uc)));
    } else if (!current.empty()) {
      out.push_back(current);
      current.clear();
    }
  }
  if (!current.empty()) out.push_back(current);
  return out;
}

std::string BaseName(std::string_view path) {
  const size_t slash = path.find_last_of("\\/");
  return std::string(slash == std::string_view::npos ? path : path.substr(slash + 1));
}

bool IsHelperBinary(std::string_view lowerName) {
  static const char* kBad[] = {"unins",      "crashhandler", "crashreport", "vc_redist",
                               "setup",      "installer",    "dotnet",      "directx",
                               "easyanticheat", "eac_",     "battleeye",   "steamerror"};
  for (const char* bad : kBad)
    if (lowerName.find(bad) != std::string_view::npos) return true;
  return false;
}

}  // namespace

std::vector<std::string> ParseSteamLibraryFolders(std::string_view vdf) {
  std::vector<std::string> paths;
  size_t pos = 0;
  while (true) {
    const size_t key = vdf.find("\"path\"", pos);
    if (key == std::string_view::npos) break;
    pos = key + 6;
    std::string value;
    if (ReadQuoted(vdf, &pos, &value) && !value.empty()) paths.push_back(std::move(value));
  }
  return paths;
}

bool ParseSteamAppManifest(std::string_view acf, SteamAppManifest* out) {
  if (!out) return false;
  SteamAppManifest manifest;
  if (!ReadKeyValue(acf, "appid", &manifest.appId)) return false;
  if (!ReadKeyValue(acf, "name", &manifest.name)) return false;
  if (!ReadKeyValue(acf, "installdir", &manifest.installDir)) return false;
  if (manifest.name.empty() || manifest.installDir.empty()) return false;
  *out = std::move(manifest);
  return true;
}

std::string PickGameExecutable(std::string_view gameName,
                               const std::vector<std::string>& relativeExes) {
  const std::vector<std::string> nameTokens = Tokens(gameName);
  const std::string flatName = [&] {
    std::string s;
    for (const std::string& t : nameTokens) s += t;
    return s;
  }();
  const std::string initials = [&] {
    std::string s;
    for (const std::string& t : nameTokens) {
      if (!t.empty() && std::isalpha(static_cast<unsigned char>(t.front())))
        s.push_back(t.front());
      else
        s += t;  // digits ("2" in Counter-Strike 2) stay whole
    }
    return s;
  }();

  int bestScore = 0;
  std::string best;

  for (const std::string& relative : relativeExes) {
    std::string base = BaseName(relative);
    if (base.size() < 5) continue;
    std::string lowerBase = base;
    for (char& c : lowerBase) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (lowerBase.size() < 4 || lowerBase.substr(lowerBase.size() - 4) != ".exe") continue;
    if (IsHelperBinary(lowerBase)) continue;

    const std::string stem = lowerBase.substr(0, lowerBase.size() - 4);
    const std::string flatStem = [&] {
      std::string s;
      for (const std::string& t : Tokens(stem)) s += t;
      return s;
    }();

    int score = 0;
    if (!flatName.empty() && flatStem == flatName) score += 6;
    else if (initials.size() >= 2 && flatStem == initials) score += 6;  // "cs2", "d2"
    else if (!flatName.empty() && (flatStem.find(flatName) != std::string::npos ||
                                   flatName.find(flatStem) != std::string::npos))
      score += 3;

    for (const std::string& token : Tokens(stem)) {
      if (token.size() < 3) continue;
      if (std::find(nameTokens.begin(), nameTokens.end(), token) != nameTokens.end()) score += 2;
    }
    if (relative.find('\\') == std::string::npos && relative.find('/') == std::string::npos)
      score += 1;  // root-level binaries are usually the game itself
    if (score > bestScore) {
      bestScore = score;
      best = relative;
    }
  }

  return bestScore >= 3 ? best : std::string();
}

}  // namespace f4
