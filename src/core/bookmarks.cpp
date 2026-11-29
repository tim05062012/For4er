#include "core/bookmarks.h"

#include <algorithm>

namespace f4 {

bool IsBookmarked(const std::vector<HistoryEntry>& bookmarks, std::string_view url) {
  if (url.empty()) return false;
  return std::any_of(bookmarks.begin(), bookmarks.end(),
                     [url](const HistoryEntry& e) { return e.url == url; });
}

bool ToggleBookmark(std::vector<HistoryEntry>* bookmarks, HistoryEntry entry, size_t limit) {
  if (!bookmarks || entry.url.empty()) return false;
  if (IsBookmarked(*bookmarks, entry.url)) {
    RemoveBookmark(bookmarks, entry.url);
    return false;
  }
  bookmarks->insert(bookmarks->begin(), std::move(entry));
  if (bookmarks->size() > limit) bookmarks->resize(limit);
  return true;
}

bool RemoveBookmark(std::vector<HistoryEntry>* bookmarks, std::string_view url) {
  if (!bookmarks) return false;
  const auto it = std::remove_if(bookmarks->begin(), bookmarks->end(),
                                 [url](const HistoryEntry& e) { return e.url == url; });
  const bool removed = it != bookmarks->end();
  bookmarks->erase(it, bookmarks->end());
  return removed;
}

}  // namespace f4
