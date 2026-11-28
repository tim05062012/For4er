#pragma once
#include <cstdint>
#include <string>

namespace f4 {

std::string FormatBytes(uint64_t bytes);
std::string FormatPercent(double percent);

}  // namespace f4
