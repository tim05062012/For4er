#pragma once
// Parsing of Valve's VDF/ACF files plus a heuristic for picking a game's executable.
// Pure string logic so Steam detection is testable without Steam installed.
#include <string>
#include <string_view>
#include <vector>

namespace f4 {

struct SteamAppManifest {
  std::string appId;
  std::string name;
  std::string installDir;
};

// "libraryfolders.vdf" -> absolute library paths (escaped backslashes decoded).
std::vector<std::string> ParseSteamLibraryFolders(std::string_view vdf);

bool ParseSteamAppManifest(std::string_view acf, SteamAppManifest* out);

// Chooses the most likely game executable from relative paths inside the install folder.
// Returns an empty string when nothing plausibly matches. Prefers root-level files and
// rejects obvious helper binaries.
std::string PickGameExecutable(std::string_view gameName,
                               const std::vector<std::string>& relativeExes);

}  // namespace f4
