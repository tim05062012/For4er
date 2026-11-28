#pragma once
#include <string>

#include "core/config.h"

namespace f4w {

// Internal pages are rendered via NavigateToString and talk to the shell over
// window.chrome.webview.postMessage("f4:...").
std::wstring BuildInternalPage(const std::string& page, const f4::Config& cfg,
                               const std::wstring& configPath, const std::wstring& engineVersion,
                               const std::wstring& version, bool portable = false,
                               const std::wstring& dataRoot = L"");

}  // namespace f4w
