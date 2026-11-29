#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/config.h"
#include "core/history.h"
#include "win/Extensions.h"

namespace f4w {

struct DownloadView {
  std::wstring name;
  std::wstring path;
  std::wstring state;  // "in progress" / "completed" / "interrupted"
  uint64_t received = 0;
  uint64_t total = 0;  // 0 = unknown
};

struct PageContext {
  const f4::Config* cfg = nullptr;
  std::wstring configPath;
  std::wstring engineVersion;
  std::wstring version;
  std::wstring dataRoot;
  bool portable = false;
  const std::vector<f4::HistoryEntry>* history = nullptr;
  const std::vector<f4::HistoryEntry>* bookmarks = nullptr;
  const std::vector<DownloadView>* downloads = nullptr;
  const std::vector<InstalledExtension>* extensions = nullptr;
  bool extensionsSupported = false;
  int restoreTabs = 0;
};

// Internal pages are rendered via NavigateToString and talk to the shell over
// window.chrome.webview.postMessage("f4:...").
std::wstring BuildInternalPage(const std::string& page, const PageContext& ctx);

}  // namespace f4w
