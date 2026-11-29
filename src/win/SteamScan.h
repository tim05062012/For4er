#pragma once
#include <string>
#include <vector>

namespace f4w {

struct SteamSuggestion {
  std::string exe;   // file name, e.g. "cs2.exe"
  std::string name;  // display name from the manifest
};

// Reads the Steam library manifests for installed games and guesses each game's
// executable. Returns an empty list when Steam is not installed.
std::vector<SteamSuggestion> ScanSteamLibrary();

}  // namespace f4w
