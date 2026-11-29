#pragma once
#include <string>

namespace f4w {

// Registers For4er's capabilities under HKCU so it appears in Windows' default-apps list,
// then the caller opens that settings page. Windows does not allow silent takeover.
bool RegisterBrowserCapabilities(const std::wstring& exePath);
void OpenDefaultAppsSettings();

}  // namespace f4w
