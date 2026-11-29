#include "core/downloads.h"

#include <algorithm>

#include "core/tsv.h"

namespace f4 {

std::string SerializeDownloads(const std::vector<DownloadRecord>& entries) {
  std::string out;
  for (const DownloadRecord& e : entries) {
    out += std::to_string(e.timeMs);
    out.push_back('\t');
    out += EscapeTsvField(e.state);
    out.push_back('\t');
    out += std::to_string(e.received);
    out.push_back('\t');
    out += std::to_string(e.total);
    out.push_back('\t');
    out += EscapeTsvField(e.path);
    out.push_back('\t');
    out += EscapeTsvField(e.name);
    out.push_back('\n');
  }
  return out;
}

std::vector<DownloadRecord> ParseDownloads(std::string_view text) {
  std::vector<DownloadRecord> out;
  size_t pos = 0;
  while (pos < text.size()) {
    const size_t nl = text.find('\n', pos);
    std::string_view line =
        text.substr(pos, (nl == std::string_view::npos ? text.size() : nl) - pos);
    pos = (nl == std::string_view::npos) ? text.size() : nl + 1;
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    if (line.empty() || line.front() == '#') continue;

    // time \t state \t received \t total \t path \t name
    std::string_view fields[6];
    size_t start = 0;
    int count = 0;
    for (int i = 0; i < 5; ++i) {
      const size_t tab = line.find('\t', start);
      if (tab == std::string_view::npos) break;
      fields[count++] = line.substr(start, tab - start);
      start = tab + 1;
    }
    if (count != 5) continue;
    fields[5] = line.substr(start);

    DownloadRecord e;
    try {
      e.timeMs = std::stoull(std::string(fields[0]));
      e.received = std::stoull(std::string(fields[2]));
      e.total = std::stoull(std::string(fields[3]));
    } catch (...) {
      continue;
    }
    e.state = UnescapeTsvField(fields[1]);
    e.path = UnescapeTsvField(fields[4]);
    e.name = UnescapeTsvField(fields[5]);
    if (e.path.empty()) continue;
    out.push_back(std::move(e));
  }
  return out;
}

void UpsertDownload(std::vector<DownloadRecord>* entries, DownloadRecord record, size_t limit) {
  if (!entries || record.path.empty()) return;
  for (DownloadRecord& existing : *entries) {
    if (existing.path != record.path) continue;
    if (!record.name.empty()) existing.name = record.name;
    if (!record.state.empty()) existing.state = record.state;
    if (record.received > 0) existing.received = record.received;
    if (record.total > 0) existing.total = record.total;
    return;
  }
  entries->insert(entries->begin(), std::move(record));
  if (entries->size() > limit) entries->resize(limit);
}

}  // namespace f4
