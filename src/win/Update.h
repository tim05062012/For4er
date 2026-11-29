#pragma once
#include <string>

namespace f4w {

struct UpdateInfo {
  bool ok = false;       // the request succeeded
  bool newer = false;    // the published tag is ahead of this build
  std::wstring latest;   // tag name, e.g. "v2.0.0"
  std::wstring url;      // release page
  std::wstring error;
};

// Queries the public GitHub releases API. Blocking: call from a worker thread.
UpdateInfo CheckLatestRelease(const std::wstring& currentVersion);

}  // namespace f4w
