#include "core/history.h"

#include "core/url.h"

namespace f4 {
namespace {

std::string EscapeField(std::string_view value) {
  std::string out;
  out.reserve(value.size());
  for (char c : value) {
    switch (c) {
      case '\\': out += "\\\\"; break;
      case '\t': out += "\\t"; break;
      case '\n': out += "\\n"; break;
      case '\r': out += "\\r"; break;
      default: out.push_back(c);
    }
  }
  return out;
}

std::string UnescapeField(std::string_view value) {
  std::string out;
  out.reserve(value.size());
  for (size_t i = 0; i < value.size(); ++i) {
    if (value[i] != '\\' || i + 1 >= value.size()) {
      out.push_back(value[i]);
      continue;
    }
    switch (value[++i]) {
      case 't': out.push_back('\t'); break;
      case 'n': out.push_back('\n'); break;
      case 'r': out.push_back('\r'); break;
      case '\\': out.push_back('\\'); break;
      default: out.push_back(value[i]); break;
    }
  }
  return out;
}

bool ContainsCI(std::string_view haystack, std::string_view needle) {
  if (needle.empty()) return true;
  return ToLowerAscii(haystack).find(ToLowerAscii(needle)) != std::string::npos;
}

}  // namespace

std::string SerializeHistory(const std::vector<HistoryEntry>& entries) {
  std::string out;
  for (const HistoryEntry& e : entries) {
    out += std::to_string(e.timeMs);
    out.push_back('\t');
    out += EscapeField(e.url);
    out.push_back('\t');
    out += EscapeField(e.title);
    out.push_back('\n');
  }
  return out;
}

std::vector<HistoryEntry> ParseHistory(std::string_view text) {
  std::vector<HistoryEntry> out;
  size_t pos = 0;
  while (pos < text.size()) {
    const size_t nl = text.find('\n', pos);
    std::string_view line =
        text.substr(pos, (nl == std::string_view::npos ? text.size() : nl) - pos);
    pos = (nl == std::string_view::npos) ? text.size() : nl + 1;

    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    if (line.empty() || line.front() == '#') continue;

    const size_t tab1 = line.find('\t');
    if (tab1 == std::string_view::npos) continue;
    const size_t tab2 = line.find('\t', tab1 + 1);
    if (tab2 == std::string_view::npos) continue;

    HistoryEntry e;
    try {
      e.timeMs = std::stoull(std::string(line.substr(0, tab1)));
    } catch (...) {
      continue;
    }
    e.url = UnescapeField(line.substr(tab1 + 1, tab2 - tab1 - 1));
    e.title = UnescapeField(line.substr(tab2 + 1));
    if (!e.url.empty()) out.push_back(std::move(e));
  }
  return out;
}

void PushHistory(std::vector<HistoryEntry>* entries, HistoryEntry entry, size_t limit) {
  if (!entries || entry.url.empty()) return;
  if (!entries->empty() && entries->front().url == entry.url &&
      entry.timeMs >= entries->front().timeMs &&
      entry.timeMs - entries->front().timeMs < 5000) {
    if (!entry.title.empty()) entries->front().title = std::move(entry.title);
    entries->front().timeMs = entry.timeMs;
    return;
  }
  entries->insert(entries->begin(), std::move(entry));
  if (entries->size() > limit) entries->resize(limit);
}

std::vector<HistoryEntry> SearchHistory(const std::vector<HistoryEntry>& entries,
                                        std::string_view query, size_t limit) {
  std::vector<HistoryEntry> out;
  for (const HistoryEntry& e : entries) {
    if (!query.empty() && !ContainsCI(e.url, query) && !ContainsCI(e.title, query)) continue;
    out.push_back(e);
    if (out.size() >= limit) break;
  }
  return out;
}

}  // namespace f4
