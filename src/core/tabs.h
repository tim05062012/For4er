#pragma once
// Tab parking policy: which background tabs have been idle long enough to drop into the
// low-memory tier. Pure arithmetic so the behaviour is testable without waiting minutes.
#include <cstdint>
#include <vector>

namespace f4 {

struct TabActivity {
  uint64_t id = 0;
  uint64_t lastActiveMs = 0;
};

// Oldest idle tabs first, never the active tab, only tabs idle for at least `idleMs`.
std::vector<uint64_t> SelectTabsToPark(const std::vector<TabActivity>& tabs, uint64_t nowMs,
                                       uint64_t idleMs, uint64_t activeId, size_t maxParked);

// Horizontal tab-strip scroll: 0 when everything fits, never negative, never past the end.
int ClampTabScroll(int desired, int contentWidth, int viewWidth);

}  // namespace f4
