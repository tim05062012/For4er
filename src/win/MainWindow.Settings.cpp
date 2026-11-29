#include <dwmapi.h>

#include <cstdio>

#include "core/search.h"
#include "core/theme.h"
#include "win/MainWindow.h"
#include "win/Store.h"
#include "win/Text.h"

namespace f4w {
namespace {

COLORREF ToColor(uint32_t rgb) {
  return RGB((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF);
}

std::wstring JsonEscape(std::wstring text) {
  for (wchar_t& c : text)
    if (c == L'"' || c == L'\\') c = L'\'';
  return text;
}

}  // namespace

void MainWindow::ApplyTheme() {
  const f4::Theme* found = f4::FindTheme(cfg_.theme);
  const f4::Theme& t = found ? *found : f4::DefaultTheme();

  palette_.bg = ToColor(t.bg);
  palette_.chrome = ToColor(t.chrome);
  palette_.tabActive = ToColor(t.tabActive);
  palette_.tabHover = ToColor(t.tabHover);
  palette_.line = ToColor(t.line);
  palette_.text = ToColor(t.text);
  palette_.dim = ToColor(t.dim);
  palette_.accent = ToColor(t.accent);
  palette_.field = ToColor(t.field);
  palette_.danger = ToColor(t.danger);
  palette_.dark = t.dark;

  if (brushEdit_) DeleteObject(brushEdit_);
  brushEdit_ = CreateSolidBrush(palette_.field);
  if (edit_) InvalidateRect(edit_, nullptr, TRUE);

  if (!hwnd_) return;
  BOOL dark = palette_.dark ? TRUE : FALSE;
  DwmSetWindowAttribute(hwnd_, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof(dark));
  COLORREF caption = palette_.chrome;
  DwmSetWindowAttribute(hwnd_, 35 /* DWMWA_CAPTION_COLOR */, &caption, sizeof(caption));
  RedrawWindow(hwnd_, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

void MainWindow::SaveConfig() { WriteFileUtf8(configPath_, cfg_.Serialize()); }

void MainWindow::ApplySettingFromUi(const std::string& key, const std::string& value,
                                    uint64_t tabId) {
  Tab* tab = FindTab(tabId);
  if (!tab) return;

  std::string error;
  if (!cfg_.ApplySetting(key, value, &error)) {
    PostSaved(*tab, error);
    return;
  }

  SaveConfig();
  if (key == "theme") ApplyTheme();
  if (key == "poll_ms") SetTimer(hwnd_, kTimerGame, static_cast<UINT>(cfg_.pollMs), nullptr);
  PostSaved(*tab, "");
}

void MainWindow::PostSaved(Tab& tab, const std::string& error, int steamAdded) {
  if (!tab.webview) return;
  wchar_t json[896];
  swprintf(json, 896,
           L"{\"f4saved\":true,\"error\":\"%s\",\"engineUrl\":\"%s\",\"theme\":\"%s\","
           L"\"steamAdded\":%d}",
           JsonEscape(Utf8ToWide(error)).c_str(),
           JsonEscape(Utf8ToWide(f4::EffectiveSearchTemplate(cfg_))).c_str(),
           JsonEscape(Utf8ToWide(cfg_.theme)).c_str(), steamAdded);
  tab.webview->PostWebMessageAsJson(json);
}

}  // namespace f4w
