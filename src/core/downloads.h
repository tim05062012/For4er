#pragma once
// Persisted download list: survives restarts so the downloads page is not empty after a
// reboot. Same TSV style as history.
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace f4 {

struct DownloadRecord {
  uint64_t timeMs = 0;
  std::string path;
  std::string name;
  std::string state;  // "in progress" / "completed" / "interrupted"
  uint64_t received = 0;
  uint64_t total = 0;
};

std::string SerializeDownloads(const std::vector<DownloadRecord>& entries);
std::vector<DownloadRecord> ParseDownloads(std::string_view text);

// Matches by path: updates in place, or inserts at the front. Newest first, capped.
void UpsertDownload(std::vector<DownloadRecord>* entries, DownloadRecord record, size_t limit = 200);

}  // namespace f4
