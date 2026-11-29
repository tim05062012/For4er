#include "core/sites.h"

#include <algorithm>
#include <unordered_map>

#include "core/url.h"

namespace f4 {
namespace {

struct Accumulator {
  TopSite site;
  uint64_t latest = 0;
};

}  // namespace

std::vector<TopSite> TopSites(const std::vector<HistoryEntry>& history, size_t limit) {
  std::unordered_map<std::string, Accumulator> byHost;

  for (const HistoryEntry& entry : history) {
    if (entry.url.rfind("http", 0) != 0) continue;
    const std::string host = HostOf(entry.url);
    if (host.empty() || host == "for4er") continue;

    Accumulator& acc = byHost[host];
    acc.site.host = host;
    ++acc.site.visits;
    if (entry.timeMs >= acc.latest) {
      acc.latest = entry.timeMs;
      acc.site.url = entry.url;
      if (!entry.title.empty()) acc.site.title = entry.title;
    }
  }

  std::vector<Accumulator> ordered;
  ordered.reserve(byHost.size());
  for (auto& [host, acc] : byHost) ordered.push_back(std::move(acc));

  std::sort(ordered.begin(), ordered.end(), [](const Accumulator& a, const Accumulator& b) {
    if (a.site.visits != b.site.visits) return a.site.visits > b.site.visits;
    if (a.latest != b.latest) return a.latest > b.latest;
    return a.site.host < b.site.host;
  });

  std::vector<TopSite> out;
  for (const Accumulator& acc : ordered) {
    if (out.size() >= limit) break;
    out.push_back(acc.site);
  }
  return out;
}

uint32_t ColorForText(std::string_view text) {
  static const uint32_t kPalette[] = {
      0x7C5CFF, 0x22D3EE, 0xA3E635, 0xFB923C,
      0xF472B6, 0x60A5FA, 0xFACC15, 0x34D399,
  };
  uint32_t hash = 2166136261u;
  for (unsigned char c : text) {
    hash ^= c;
    hash *= 16777619u;
  }
  return kPalette[hash % (sizeof(kPalette) / sizeof(kPalette[0]))];
}

}  // namespace f4
