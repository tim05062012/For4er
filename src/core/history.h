#pragma once
// Navigation history, stored as escaped TSV so it stays human-inspectable and needs no
// database. Pure logic; the shell owns the file.
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace f4 {

struct HistoryEntry {
  uint64_t timeMs = 0;  // unix epoch milliseconds
  std::string url;
  std::string title;
};

std::string SerializeHistory(const std::vector<HistoryEntry>& entries);
std::vector<HistoryEntry> ParseHistory(std::string_view text);

// Newest first. A repeat of the same URL within 5 s updates the existing entry instead of
// flooding the list (redirects, reloads).
void PushHistory(std::vector<HistoryEntry>* entries, HistoryEntry entry, size_t limit = 5000);

// Case-insensitive substring match on URL or title, order preserved.
std::vector<HistoryEntry> SearchHistory(const std::vector<HistoryEntry>& entries,
                                        std::string_view query, size_t limit = 200);

}  // namespace f4
