#pragma once
// Where For4er keeps its state. Installed builds use the standard per-user locations;
// portable builds keep everything in <exe dir>\data so it travels with the folder.
#include <string>
#include <string_view>

namespace f4 {

struct AppPaths {
  std::wstring dataRoot;  // folder that holds config/session/profile
  std::wstring config;    // for4er.ini
  std::wstring session;   // session.ini
  std::wstring userData;  // WebView2 profile
  std::wstring trace;     // trace.log
  bool portable = false;
};

// exeDir: folder containing for4er.exe. roamingAppData: %APPDATA%.
// localAppData: %LOCALAPPDATA%. Trailing separators are tolerated.
AppPaths ResolvePaths(std::wstring_view exeDir, std::wstring_view roamingAppData,
                      std::wstring_view localAppData, bool portable);

}  // namespace f4
