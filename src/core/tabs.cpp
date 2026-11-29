#include "core/tabs.h"

#include <algorithm>

namespace f4 {

std::vector<uint64_t> SelectTabsToPark(const std::vector<TabActivity>& tabs, uint64_t nowMs,
                                       uint64_t idleMs, uint64_t activeId, size_t maxParked) {
  std::vector<TabActivity> candidates;
  candidates.reserve(tabs.size());
  for (const TabActivity& tab : tabs) {
    if (tab.id == activeId) continue;
    if (nowMs < tab.lastActiveMs) continue;
    if (nowMs - tab.lastActiveMs < idleMs) continue;
    candidates.push_back(tab);
  }

  std::sort(candidates.begin(), candidates.end(), [](const TabActivity& a, const TabActivity& b) {
    if (a.lastActiveMs != b.lastActiveMs) return a.lastActiveMs < b.lastActiveMs;
    return a.id < b.id;
  });

  std::vector<uint64_t> out;
  for (const TabActivity& tab : candidates) {
    if (out.size() >= maxParked) break;
    out.push_back(tab.id);
  }
  return out;
}

int ClampTabScroll(int desired, int contentWidth, int viewWidth) {
  if (contentWidth <= viewWidth) return 0;
  if (desired < 0) return 0;
  const int maxScroll = contentWidth - viewWidth;
  return desired > maxScroll ? maxScroll : desired;
}

}  // namespace f4
