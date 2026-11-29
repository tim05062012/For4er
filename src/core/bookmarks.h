#pragma once
// Bookmarks reuse the history record shape (time + url + title) and its TSV format.
#include <string>
#include <string_view>
#include <vector>

#include "core/history.h"

namespace f4 {

bool IsBookmarked(const std::vector<HistoryEntry>& bookmarks, std::string_view url);

// Adds the entry if the URL is not present, otherwise removes it. Returns true when the
// URL ended up bookmarked.
bool ToggleBookmark(std::vector<HistoryEntry>* bookmarks, HistoryEntry entry, size_t limit = 1000);

bool RemoveBookmark(std::vector<HistoryEntry>* bookmarks, std::string_view url);

}  // namespace f4
