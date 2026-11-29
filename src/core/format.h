#pragma once
#include <cstdint>
#include <string>

namespace f4 {

std::string FormatBytes(uint64_t bytes);
std::string FormatPercent(double percent);
std::string FormatRelativeTime(uint64_t thenMs, uint64_t nowMs);

}  // namespace f4
