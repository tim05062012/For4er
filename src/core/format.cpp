#include "core/format.h"

#include <cmath>
#include <cstdio>

namespace f4 {

std::string FormatBytes(uint64_t bytes) {
  char buf[64];
  const double mb = 1024.0 * 1024.0;
  const double gb = mb * 1024.0;
  if (bytes >= static_cast<uint64_t>(gb)) {
    std::snprintf(buf, sizeof(buf), "%.2f GB", static_cast<double>(bytes) / gb);
  } else if (bytes >= static_cast<uint64_t>(mb)) {
    std::snprintf(buf, sizeof(buf), "%.0f MB", static_cast<double>(bytes) / mb);
  } else if (bytes >= 1024) {
    std::snprintf(buf, sizeof(buf), "%.0f KB", static_cast<double>(bytes) / 1024.0);
  } else {
    std::snprintf(buf, sizeof(buf), "%llu B", static_cast<unsigned long long>(bytes));
  }
  return buf;
}

std::string FormatPercent(double percent) {
  if (percent < 0) percent = 0;
  char buf[32];
  std::snprintf(buf, sizeof(buf), "%.1f%%", percent);
  return buf;
}

}  // namespace f4
