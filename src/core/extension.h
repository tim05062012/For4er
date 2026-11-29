#pragma once
// Reading and describing an unpacked extension's manifest.json.
#include <string>
#include <string_view>
#include <vector>

namespace f4 {

struct ExtensionManifest {
  std::string name;
  std::string version;
  std::string description;
  int manifestVersion = 0;
  std::vector<std::string> permissions;      // "permissions"
  std::vector<std::string> hostPermissions;  // "host_permissions"
  std::vector<std::string> matches;          // content_scripts[].matches
};

bool ParseExtensionManifest(std::string_view json, ExtensionManifest* out,
                            std::string* error = nullptr);

// Stable, filesystem-safe folder name for For4er's managed copy of an extension.
std::string ExtensionFolderName(std::string_view sourcePath, std::string_view name);

// Human summary for the manager UI: "storage, tabs +2 · 3 sites".
std::string ExtensionPermissionSummary(const ExtensionManifest& manifest, size_t maxItems = 3);

}  // namespace f4
