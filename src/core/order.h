#pragma once
// Small sequence helpers used by tab reordering.
#include <cstddef>
#include <utility>
#include <vector>

namespace f4 {

// Moves the element at `from` so that it lands at index `to`. No-op when out of range.
template <class T>
void MoveItem(std::vector<T>& items, size_t from, size_t to) {
  if (from >= items.size() || to >= items.size() || from == to) return;
  T value = std::move(items[from]);
  items.erase(items.begin() + static_cast<std::ptrdiff_t>(from));
  items.insert(items.begin() + static_cast<std::ptrdiff_t>(to), std::move(value));
}

}  // namespace f4
