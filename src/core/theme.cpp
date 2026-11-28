#include "core/theme.h"

#include <cctype>

namespace f4 {
namespace {

Theme Make(std::string id, std::string label, bool dark, uint32_t bg, uint32_t chrome,
           uint32_t tabActive, uint32_t tabHover, uint32_t line, uint32_t text, uint32_t dim,
           uint32_t accent, uint32_t field, uint32_t danger) {
  Theme t;
  t.id = std::move(id);
  t.label = std::move(label);
  t.dark = dark;
  t.bg = bg;
  t.chrome = chrome;
  t.tabActive = tabActive;
  t.tabHover = tabHover;
  t.line = line;
  t.text = text;
  t.dim = dim;
  t.accent = accent;
  t.field = field;
  t.danger = danger;
  return t;
}

int HexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

}  // namespace

const std::vector<Theme>& BuiltinThemes() {
  static const std::vector<Theme> kThemes = {
      Make("forge", "Forge", true, 0x0F1115, 0x14171D, 0x1E222C, 0x181C24, 0x262C3A, 0xE7E9F0,
           0x8B93A7, 0x7C5CFF, 0x0B0D12, 0xFF5C7A),
      Make("abyss", "Abyss", true, 0x07131A, 0x0B1B24, 0x102833, 0x0D2029, 0x1B3742, 0xDDEEF5,
           0x6F93A3, 0x22D3EE, 0x050F15, 0xFF6B81),
      Make("toxic", "Toxic", true, 0x0B0F0A, 0x11170F, 0x1A2416, 0x141C12, 0x2A3626, 0xE6F0DC,
           0x8A9A80, 0xA3E635, 0x080B07, 0xFF5C6E),
      Make("ember", "Ember", true, 0x120E0B, 0x1A1410, 0x261C16, 0x1E1712, 0x3A2A20, 0xF2E9E2,
           0xA89080, 0xFB923C, 0x0D0A08, 0xFF5C7A),
      Make("mono", "Mono", true, 0x101012, 0x17171A, 0x232327, 0x1C1C20, 0x323238, 0xECECEF,
           0x9A9AA2, 0xD4D4DC, 0x0C0C0E, 0xFF6B6B),
      Make("daylight", "Daylight", false, 0xF3F4F7, 0xFBFBFD, 0xE7E9F0, 0xEFF1F6, 0xD6D9E3,
           0x1A1D24, 0x646A7A, 0x5B3DF5, 0xFFFFFF, 0xD92D45),
  };
  return kThemes;
}

const Theme* FindTheme(std::string_view id) {
  for (const Theme& t : BuiltinThemes())
    if (t.id == id) return &t;
  return nullptr;
}

const Theme& DefaultTheme() { return BuiltinThemes().front(); }

bool ParseHexColor(std::string_view text, uint32_t* out) {
  if (!out) return false;
  if (!text.empty() && text.front() == '#') text.remove_prefix(1);
  if (text.size() != 6) return false;
  uint32_t value = 0;
  for (char c : text) {
    const int d = HexDigit(c);
    if (d < 0) return false;
    value = (value << 4) | static_cast<uint32_t>(d);
  }
  *out = value;
  return true;
}

std::string ToHexColor(uint32_t rgb) {
  static const char* kHex = "0123456789ABCDEF";
  std::string out;
  out.reserve(6);
  for (int shift = 20; shift >= 0; shift -= 4) out.push_back(kHex[(rgb >> shift) & 0xF]);
  return out;
}

}  // namespace f4
