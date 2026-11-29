#pragma once
#include <string>
#include <vector>

namespace f4w {

struct InstalledExtension {
  std::string folder;       // relative folder under the managed extensions directory
  std::string id;           // id assigned by the WebView2 profile
  std::string name;
  std::string version;
  std::string permissions;  // human summary from the manifest
  bool enabled = true;
};

}  // namespace f4w
