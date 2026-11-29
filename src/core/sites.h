#pragma once
// New-tab content and tab identity colours, derived from history. Pure logic.
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "core/history.h"

namespace f4 {

struct TopSite {
  std::string host;
  std::string url;    // most recent URL for that host
  std::string title;  // most recent non-empty title
  int visits = 0;
};

// Most visited hosts first; ties broken by recency. Internal/about pages are ignored.
std::vector<TopSite> TopSites(const std::vector<HistoryEntry>& history, size_t limit = 8);

// Deterministic, readable accent for a host/letter tile. Same input -> same 0xRRGGBB.
uint32_t ColorForText(std::string_view text);

}  // namespace f4
