#pragma once
// Chrome palette. Pure data + parsing so themes are unit tested and the Win32 layer only
// converts 0xRRGGBB to COLORREF.
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace f4 {

struct Theme {
  std::string id;
  std::string label;
  bool dark = true;
  uint32_t bg = 0;
  uint32_t chrome = 0;
  uint32_t tabActive = 0;
  uint32_t tabHover = 0;
  uint32_t line = 0;
  uint32_t text = 0;
  uint32_t dim = 0;
  uint32_t accent = 0;
  uint32_t field = 0;
  uint32_t danger = 0;
};

const std::vector<Theme>& BuiltinThemes();
const Theme* FindTheme(std::string_view id);
const Theme& DefaultTheme();

// "7C5CFF" or "#7c5cff" -> 0x7C5CFF.
bool ParseHexColor(std::string_view text, uint32_t* out);
std::string ToHexColor(uint32_t rgb);

}  // namespace f4
