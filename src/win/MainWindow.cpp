#include "win/MainWindow.h"

#include <commctrl.h>
#include <dwmapi.h>
#include <shellapi.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cwctype>

#include "core/downloads.h"
#include "core/format.h"
#include "core/order.h"
#include "core/sites.h"
#include "core/tabs.h"
#include "core/url.h"
#include "win/DefaultBrowser.h"
#include "version.h"
#include "win/InternalPages.h"
#include "win/Power.h"
#include "win/ProcStats.h"
#include "win/Resources.h"
#include "win/Store.h"
#include "win/Text.h"

namespace f4w {
namespace {

constexpr wchar_t kClassName[] = L"For4erMainWindow";

COLORREF ToColor(uint32_t rgb) {
  return RGB((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF);
}

UINT DpiOf(HWND hwnd) {
  using Fn = UINT(WINAPI*)(HWND);
  auto fn = reinterpret_cast<Fn>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow"));
  const UINT dpi = fn ? fn(hwnd) : 96;
  return dpi == 0 ? 96 : dpi;
}

void FillRectColor(HDC dc, const RECT& r, COLORREF color) {
  HBRUSH brush = CreateSolidBrush(color);
  FillRect(dc, &r, brush);
  DeleteObject(brush);
}

void FillRound(HDC dc, const RECT& r, int radius, COLORREF color) {
  HBRUSH brush = CreateSolidBrush(color);
  HPEN pen = CreatePen(PS_SOLID, 1, color);
  HGDIOBJ oldBrush = SelectObject(dc, brush);
  HGDIOBJ oldPen = SelectObject(dc, pen);
  RoundRect(dc, r.left, r.top, r.right, r.bottom, radius, radius);
  SelectObject(dc, oldBrush);
  SelectObject(dc, oldPen);
  DeleteObject(brush);
  DeleteObject(pen);
}

void StrokeRound(HDC dc, const RECT& r, int radius, COLORREF color, int width) {
  HPEN pen = CreatePen(PS_SOLID, width, color);
  HGDIOBJ oldPen = SelectObject(dc, pen);
  HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(NULL_BRUSH));
  RoundRect(dc, r.left, r.top, r.right, r.bottom, radius, radius);
  SelectObject(dc, oldBrush);
  SelectObject(dc, oldPen);
  DeleteObject(pen);
}

RECT MakeRect(int x, int y, int w, int h) { return RECT{x, y, x + w, y + h}; }

void TextIn(HDC dc, HFONT font, COLORREF color, const std::wstring& text, RECT r, UINT flags) {
  HGDIOBJ old = SelectObject(dc, font);
  SetTextColor(dc, color);
  SetBkMode(dc, TRANSPARENT);
  DrawTextW(dc, text.c_str(), static_cast<int>(text.size()), &r, flags);
  SelectObject(dc, old);
}

}  // namespace

MainWindow::MainWindow(HINSTANCE hinst, f4::Config cfg, std::wstring configPath,
                       std::wstring sessionPath)
    : hinst_(hinst),
      cfg_(std::move(cfg)),
      configPath_(std::move(configPath)),
      sessionPath_(std::move(sessionPath)) {
  createdAt_ = GetTickCount64();
}

MainWindow::~MainWindow() {
  if (fontUi_) DeleteObject(fontUi_);
  if (fontBold_) DeleteObject(fontBold_);
  if (fontSmall_) DeleteObject(fontSmall_);
  if (brushEdit_) DeleteObject(brushEdit_);
}

MainWindow* MainWindow::Create(HINSTANCE hinst, f4::Config cfg, const std::wstring& configPath,
                               const std::wstring& sessionPath) {
  auto* self = new MainWindow(hinst, std::move(cfg), configPath, sessionPath);
  if (!self->CreateNativeWindow()) {
    delete self;
    return nullptr;
  }
  return self;
}

void MainWindow::CreateFonts() {
  if (fontUi_) DeleteObject(fontUi_);
  if (fontBold_) DeleteObject(fontBold_);
  if (fontSmall_) DeleteObject(fontSmall_);
  const wchar_t* face = L"Segoe UI";
  fontUi_ = CreateFontW(-S(14), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                        DEFAULT_PITCH | FF_DONTCARE, face);
  fontBold_ = CreateFontW(-S(14), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                          OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                          DEFAULT_PITCH | FF_DONTCARE, face);
  fontSmall_ = CreateFontW(-S(12), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                           OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                           DEFAULT_PITCH | FF_DONTCARE, face);
}

bool MainWindow::CreateNativeWindow() {
  ApplyTheme();  // palette + edit brush, before anything paints

  WNDCLASSEXW wc{};
  wc.cbSize = sizeof(wc);
  wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
  wc.lpfnWndProc = &MainWindow::WndProc;
  wc.hInstance = hinst_;
  wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  wc.hIcon = static_cast<HICON>(LoadImageW(hinst_, MAKEINTRESOURCEW(IDI_FOR4ER), IMAGE_ICON,
                                           GetSystemMetrics(SM_CXICON),
                                           GetSystemMetrics(SM_CYICON), 0));
  wc.hIconSm = static_cast<HICON>(LoadImageW(hinst_, MAKEINTRESOURCEW(IDI_FOR4ER), IMAGE_ICON,
                                             GetSystemMetrics(SM_CXSMICON),
                                             GetSystemMetrics(SM_CYSMICON), 0));
  wc.hbrBackground = nullptr;
  wc.lpszClassName = kClassName;
  if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return false;

  RECT windowRect{0, 0, 1280, 820};
  AdjustWindowRectEx(&windowRect, WS_OVERLAPPEDWINDOW, FALSE, 0);

  hwnd_ = CreateWindowExW(0, kClassName, L"For4er", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT,
                          CW_USEDEFAULT, windowRect.right - windowRect.left,
                          windowRect.bottom - windowRect.top, nullptr, nullptr, hinst_, this);
  if (!hwnd_) return false;

  dpi_ = DpiOf(hwnd_);
  ApplyTheme();  // now that the window exists, also fix the title bar

  CreateFonts();
  brushEdit_ = CreateSolidBrush(palette_.field);

  edit_ = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | ES_LEFT, 0, 0,
                          100, 24, hwnd_, reinterpret_cast<HMENU>(100), hinst_, nullptr);
  if (edit_) {
    SendMessageW(edit_, WM_SETFONT, reinterpret_cast<WPARAM>(fontUi_), TRUE);
    SendMessageW(edit_, 0x1501 /* EM_SETCUEBANNER */, TRUE,
                 reinterpret_cast<LPARAM>(L"Search or enter address"));
    SetWindowSubclass(edit_, &MainWindow::EditProc, 1, reinterpret_cast<DWORD_PTR>(this));
  }

  findEdit_ = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL | ES_LEFT, 0, 0, 100,
                              24, hwnd_, reinterpret_cast<HMENU>(101), hinst_, nullptr);
  if (findEdit_) {
    SendMessageW(findEdit_, WM_SETFONT, reinterpret_cast<WPARAM>(fontUi_), TRUE);
    SendMessageW(findEdit_, 0x1501 /* EM_SETCUEBANNER */, TRUE,
                 reinterpret_cast<LPARAM>(L"Find in page"));
    SetWindowSubclass(findEdit_, &MainWindow::FindProc, 2, reinterpret_cast<DWORD_PTR>(this));
  }

  SetTimer(hwnd_, kTimerGame, static_cast<UINT>(std::max(500, cfg_.pollMs)), nullptr);
  SetTimer(hwnd_, kTimerMetrics, 1000, nullptr);
  SetTimer(hwnd_, kTimerTick, 120, nullptr);
  SetTimer(hwnd_, kTimerHousekeeping, 15000, nullptr);

  LoadHistory();
  LoadBookmarks();
  LoadDownloads();
  LoadExtensions();

  const std::wstring marker = Paths().dataRoot + L"\\.running";
  uncleanStart_ = !selftest_ && FileExists(marker);
  if (!selftest_) WriteFileUtf8(marker, "running");

  LoadWindowState();

  Layout();
  CreateEnvironment();
  return true;
}

void MainWindow::OpenUrl(const std::wstring& url) {
  if (url.empty()) return;
  AddTab(url, true);
}

void MainWindow::Show(int cmdShow) {
  ShowWindow(hwnd_, startMaximized_ ? SW_SHOWMAXIMIZED : cmdShow);
  UpdateWindow(hwnd_);
  if (Tab* tab = ActiveTab())
    if (tab->controller) tab->controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
}

LRESULT CALLBACK MainWindow::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  MainWindow* self = nullptr;
  if (msg == WM_NCCREATE) {
    auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
    self = static_cast<MainWindow*>(cs->lpCreateParams);
    self->hwnd_ = hwnd;
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
  } else {
    self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  }
  if (!self) return DefWindowProcW(hwnd, msg, wp, lp);
  const LRESULT result = self->HandleMessage(msg, wp, lp);
  if (msg == WM_NCDESTROY) {
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
    self->hwnd_ = nullptr;
  }
  return result;
}

LRESULT CALLBACK MainWindow::EditProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id,
                                      DWORD_PTR ref) {
  auto* self = reinterpret_cast<MainWindow*>(ref);
  if (self) {
    if (msg == WM_KEYDOWN) {
      if (wp == VK_RETURN) {
        self->CommitAddress();
        return 0;
      }
      if (wp == VK_ESCAPE) {
        self->CancelAddress();
        return 0;
      }
      if (wp == VK_TAB) {
        const bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
        self->CycleTab(shift ? -1 : 1);
        return 0;
      }
    }
    if (msg == WM_CHAR && (wp == VK_RETURN || wp == VK_ESCAPE)) return 0;
  }
  return DefSubclassProc(hwnd, msg, wp, lp);
}

LRESULT MainWindow::HandleMessage(UINT msg, WPARAM wp, LPARAM lp) {
  switch (msg) {
    case WM_ERASEBKGND:
      return 1;
    case WM_PAINT:
      Paint();
      return 0;
    case WM_SIZE:
      Layout();
      ApplyBounds();
      InvalidateChrome();
      return 0;
    case WM_DPICHANGED: {
      dpi_ = HIWORD(wp);
      if (dpi_ == 0) dpi_ = 96;
      CreateFonts();
      if (edit_) SendMessageW(edit_, WM_SETFONT, reinterpret_cast<WPARAM>(fontUi_), TRUE);
      auto* target = reinterpret_cast<RECT*>(lp);
      SetWindowPos(hwnd_, nullptr, target->left, target->top, target->right - target->left,
                   target->bottom - target->top, SWP_NOZORDER | SWP_NOACTIVATE);
      Layout();
      ApplyBounds();
      InvalidateChrome();
      return 0;
    }
    case WM_GETMINMAXINFO: {
      auto* mmi = reinterpret_cast<MINMAXINFO*>(lp);
      mmi->ptMinTrackSize = POINT{S(720), S(480)};
      return 0;
    }
    case WM_TIMER:
      if (wp == kTimerGame) OnGameTick();
      else if (wp == kTimerMetrics) SampleMetrics();
      else if (wp == kTimerTick) {
        if (toastOn_ && GetTickCount64() >= toastUntil_) {
          toastOn_ = false;
          Layout();
          ApplyBounds();
          InvalidateChrome();
        }
        if (selftest_) SelftestTick();
      } else if (wp == kTimerHousekeeping) {
        DiscardIdleTabs();
        MaybeSaveSession();
        if (historyDirty_) SaveHistory();
      }
      return 0;
    case WM_COMMAND:
      switch (LOWORD(wp)) {
        case kCmdHistory: OpenInternalPage(L"for4er://history"); return 0;
        case kCmdBookmarks: OpenInternalPage(L"for4er://bookmarks"); return 0;
        case kCmdDownloads: OpenInternalPage(L"for4er://downloads"); return 0;
        case kCmdExtensions: OpenInternalPage(L"for4er://extensions"); return 0;
        case kCmdSettings: OpenInternalPage(L"for4er://settings"); return 0;
        case kCmdAbout: OpenInternalPage(L"for4er://about"); return 0;
        case kCmdGameMode: ToggleManualGameMode(); return 0;
        case kCmdZoomReset: AdjustZoom(0.0); return 0;
        case kCmdCheckUpdates: CheckForUpdates(); return 0;
        case kCmdDefaultBrowser: SetAsDefaultBrowser(); return 0;
        case kCmdExit: PostMessageW(hwnd_, WM_CLOSE, 0, 0); return 0;
        case kCmdTabClose: CloseTab(contextTabId_); return 0;
        case kCmdTabDuplicate:
          if (Tab* tab = FindTab(contextTabId_)) AddTab(tab->url, true);
          return 0;
        case kCmdTabCopyUrl:
          if (Tab* tab = FindTab(contextTabId_)) CopyToClipboard(tab->url);
          return 0;
        case kCmdTabMute: ToggleTabMute(contextTabId_); return 0;
        case kCmdTabCloseOthers: {
          const uint64_t keep = contextTabId_;
          std::vector<uint64_t> ids;
          ids.reserve(tabs_.size());
          for (const auto& tab : tabs_)
            if (tab->id != keep) ids.push_back(tab->id);
          for (uint64_t id : ids) CloseTab(id);
          return 0;
        }
        default:
          break;
      }
      if (LOWORD(wp) == 101 && HIWORD(wp) == EN_CHANGE) {
        ApplyFindQuery();
        return 0;
      }
      if (HIWORD(wp) == EN_SETFOCUS || HIWORD(wp) == EN_KILLFOCUS) InvalidateChrome();
      return 0;
    case WM_CTLCOLOREDIT: {
      HDC dc = reinterpret_cast<HDC>(wp);
      SetTextColor(dc, palette_.text);
      SetBkColor(dc, palette_.field);
      return reinterpret_cast<LRESULT>(brushEdit_);
    }
    case WM_MOUSEMOVE: {
      const int x = static_cast<short>(LOWORD(lp));
      const int y = static_cast<short>(HIWORD(lp));
      if (dragTabIndex_ >= 0 && (wp & MK_LBUTTON)) {
        const int dx = x - dragStartX_;
        if (!draggingTab_ && std::abs(dx) > S(6)) draggingTab_ = true;
        if (draggingTab_) {
          dragOffsetX_ = dx;
          InvalidateChrome();
          return 0;
        }
      }
      const int oldBtn = hoverBtn_, oldTab = hoverTab_, oldClose = hoverClose_;
      const bool oldGame = hoverGame_, oldPlus = hoverPlus_;
      hoverBtn_ = -1;
      hoverTab_ = -1;
      hoverClose_ = -1;
      hoverGame_ = false;
      hoverPlus_ = false;
      for (int i = 0; i < kBtnCount; ++i)
        if (btnRect_[i].Contains(x, y)) hoverBtn_ = i;
      for (size_t i = 0; i < tabs_.size(); ++i) {
        if (tabs_[i]->rect.Contains(x, y)) {
          hoverTab_ = static_cast<int>(i);
          if (tabs_[i]->closeRect.Contains(x, y)) hoverClose_ = static_cast<int>(i);
        }
      }
      if (gameRect_.Contains(x, y)) hoverGame_ = true;
      if (plusRect_.Contains(x, y)) hoverPlus_ = true;
      if (oldBtn != hoverBtn_ || oldTab != hoverTab_ || oldClose != hoverClose_ ||
          oldGame != hoverGame_ || oldPlus != hoverPlus_)
        InvalidateChrome();
      TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd_, 0};
      TrackMouseEvent(&tme);
      return 0;
    }
    case WM_MOUSELEAVE:
      if (hoverBtn_ != -1 || hoverTab_ != -1 || hoverGame_ || hoverPlus_) {
        hoverBtn_ = hoverTab_ = hoverClose_ = -1;
        hoverGame_ = hoverPlus_ = false;
        InvalidateChrome();
      }
      return 0;
    case WM_LBUTTONDOWN: {
      const int x = static_cast<short>(LOWORD(lp));
      const int y = static_cast<short>(HIWORD(lp));
      if (findOn_ && findCloseRect_.Contains(x, y)) {
        ShowFind(false);
        return 0;
      }
      for (size_t i = 0; i < tabs_.size(); ++i) {
        if (tabs_[i]->rect.Contains(x, y)) {
          if (tabs_[i]->closeRect.Contains(x, y)) {
            CloseTab(tabs_[i]->id);
            return 0;
          }
          SelectTab(i);
          dragTabIndex_ = static_cast<int>(i);
          draggingTab_ = false;
          dragStartX_ = x;
          dragOffsetX_ = 0;
          SetCapture(hwnd_);
          return 0;
        }
      }
      if (plusRect_.Contains(x, y)) {
        NewTabCommand();
        return 0;
      }
      if (gameRect_.Contains(x, y)) {
        ToggleManualGameMode();
        return 0;
      }
      switch (hoverBtn_) {
        case kBack: GoBack(); return 0;
        case kForward: GoForward(); return 0;
        case kReload: Reload(); return 0;
        case kHome: GoHome(); return 0;
        case kStar: ToggleBookmarkForActive(); return 0;
        case kDownloads: OpenInternalPage(L"for4er://downloads"); return 0;
        case kHistory: OpenInternalPage(L"for4er://history"); return 0;
        case kBookmarks: OpenInternalPage(L"for4er://bookmarks"); return 0;
        case kMenu: ShowMainMenu(); return 0;
        default: break;
      }
      return 0;
    }
    case WM_MOUSEWHEEL: {
      RECT client{};
      GetClientRect(hwnd_, &client);
      POINT point{static_cast<short>(LOWORD(lp)), static_cast<short>(HIWORD(lp))};
      ScreenToClient(hwnd_, &point);
      if (!chromeHidden_ && point.y >= 0 && point.y < S(38)) {
        const int delta = GET_WHEEL_DELTA_WPARAM(wp);
        tabScrollX_ = f4::ClampTabScroll(tabScrollX_ - delta / 2, tabContentWidth_,
                                         std::max(0, static_cast<int>(client.right) - S(48)));
        Layout();
        InvalidateChrome();
        return 0;
      }
      break;
    }
    case WM_LBUTTONUP: {
      if (dragTabIndex_ >= 0) {
        if (draggingTab_ && dragTabIndex_ < static_cast<int>(tabs_.size())) {
          const int width = std::max(1, tabs_[static_cast<size_t>(dragTabIndex_)]->rect.w);
          const int steps = dragOffsetX_ / width;
          int target = dragTabIndex_ + steps;
          target = std::max(0, std::min(target, static_cast<int>(tabs_.size()) - 1));
          f4::MoveItem(tabs_, static_cast<size_t>(dragTabIndex_), static_cast<size_t>(target));
        }
        if (GetCapture() == hwnd_) ReleaseCapture();
        dragTabIndex_ = -1;
        draggingTab_ = false;
        dragOffsetX_ = 0;
        Layout();
        InvalidateChrome();
        return 0;
      }
      return 0;
    }
    case WM_CAPTURECHANGED:
      if (reinterpret_cast<HWND>(lp) != hwnd_ && dragTabIndex_ >= 0) {
        dragTabIndex_ = -1;
        draggingTab_ = false;
        dragOffsetX_ = 0;
        InvalidateChrome();
      }
      return 0;
    case WM_RBUTTONUP: {
      const int x = static_cast<short>(LOWORD(lp));
      const int y = static_cast<short>(HIWORD(lp));
      for (const auto& tab : tabs_) {
        if (tab->rect.Contains(x, y)) {
          contextTabId_ = tab->id;
          ShowTabMenu();
          return 0;
        }
      }
      return 0;
    }
    case WM_LBUTTONDBLCLK: {
      const int x = static_cast<short>(LOWORD(lp));
      const int y = static_cast<short>(HIWORD(lp));
      if (!chromeHidden_ && y < S(38)) {
        bool onTab = false;
        for (const auto& tab : tabs_)
          if (tab->rect.Contains(x, y)) onTab = true;
        if (!onTab) NewTabCommand();
      }
      return 0;
    }
    case WM_MBUTTONDOWN: {
      const int x = static_cast<short>(LOWORD(lp));
      const int y = static_cast<short>(HIWORD(lp));
      for (const auto& tab : tabs_) {
        if (tab->rect.Contains(x, y)) {
          CloseTab(tab->id);
          return 0;
        }
      }
      return 0;
    }
    case WM_KEYDOWN: {
      const bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
      const bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
      const bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
      bool handled = false;
      HandleAccelerator(static_cast<int>(wp), ctrl, shift, alt, &handled);
      if (handled) return 0;
      break;
    }
    case WM_SETFOCUS:
      if (Tab* tab = ActiveTab())
        if (tab->controller) tab->controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
      return 0;
    case kMsgEnvReady:
      OnEnvironmentReady(static_cast<HRESULT>(wp), reinterpret_cast<ICoreWebView2Environment*>(lp));
      if (lp) reinterpret_cast<ICoreWebView2Environment*>(lp)->Release();
      return 0;
    case kMsgTabReady:
      OnControllerReady(static_cast<uint64_t>(wp),
                        reinterpret_cast<ICoreWebView2Controller*>(lp));
      if (lp) reinterpret_cast<ICoreWebView2Controller*>(lp)->Release();
      return 0;
    case kMsgUpdate:
      HandleUpdateResult(reinterpret_cast<void*>(lp));
      return 0;
    case WM_DESTROY:
      if (updateThread_.joinable()) updateThread_.join();
      KillTimer(hwnd_, kTimerGame);
      KillTimer(hwnd_, kTimerMetrics);
      KillTimer(hwnd_, kTimerTick);
      if (!selftest_) SaveSession();
      CloseAllTabs();
      SaveHistory();
      if (!selftest_) DeleteFileW((Paths().dataRoot + L"\\.running").c_str());
      PostQuitMessage(0);
      return 0;
    default:
      break;
  }
  return DefWindowProcW(hwnd_, msg, wp, lp);
}

// ------------------------------------------------------------------ layout

void MainWindow::Layout() {
  RECT client{};
  GetClientRect(hwnd_, &client);
  const int width = client.right;
  const int height = client.bottom;

  const int tabH = chromeHidden_ ? 0 : S(38);
  const int toolH = chromeHidden_ ? 0 : S(48);
  const int toastH = (!chromeHidden_ && toastOn_) ? S(28) : 0;
  const int findH = (!chromeHidden_ && findOn_) ? S(32) : 0;

  contentRect_ = {0, tabH + toolH + toastH + findH, width, height - tabH - toolH - toastH - findH};
  if (contentRect_.h < 0) contentRect_.h = 0;

  const size_t count = tabs_.size();
  const int available = std::max(0, width - S(48));
  int tabW = S(210);
  if (count > 0) tabW = std::min(S(210), available / static_cast<int>(count));
  tabW = std::max(S(92), std::min(tabW, S(210)));
  tabContentWidth_ = static_cast<int>(count) * tabW + S(12);
  tabScrollX_ = f4::ClampTabScroll(tabScrollX_, tabContentWidth_, available);
  int x = S(6) - tabScrollX_;
  for (size_t i = 0; i < count; ++i) {
    Tab& tab = *tabs_[i];
    tab.rect = {x, S(5), tabW - S(2), tabH - S(9)};
    const int closeSize = S(16);
    tab.closeRect = {tab.rect.Right() - closeSize - S(6),
                     tab.rect.y + (tab.rect.h - closeSize) / 2, closeSize, closeSize};
    x += tabW;
  }
  plusRect_ = {x + S(4), S(9), S(24), tabH - S(18)};

  const int by = tabH + S(8);
  const int bw = S(32);
  const int leftCount = kStar + 1;
  int bx = S(8);
  for (int i = 0; i < leftCount; ++i) {
    btnRect_[i] = {bx, by, bw, bw};
    bx += bw + S(2);
  }

  const int rightCount = kBtnCount - leftCount;
  const int clusterW = rightCount * (bw + S(2));
  const int hudW = S(216);
  const int clusterX = std::max(bx + S(140), width - hudW - clusterW - S(8));
  int rx = clusterX;
  for (int i = leftCount; i < kBtnCount; ++i) {
    btnRect_[i] = {rx, by, bw, bw};
    rx += bw + S(2);
  }

  const int ax = bx + S(6);
  const int addressW = std::max(S(120), clusterX - ax - S(8));
  addressRect_ = {ax, tabH + S(9), addressW, S(30)};
  hudRect_ = {width - hudW, by, hudW - S(8), bw};
  gameRect_ = {hudRect_.x, by, S(74), bw - S(4)};
  hudRect_.x += S(80);
  hudRect_.w -= S(80);

  toastRect_ = {0, tabH + toolH, width, toastH};
  findRect_ = {0, tabH + toolH + toastH, width, findH};
  findCloseRect_ = {width - S(30), findRect_.y + S(6), S(20), S(20)};

  if (edit_) {
    if (chromeHidden_) {
      ShowWindow(edit_, SW_HIDE);
    } else {
      ShowWindow(edit_, SW_SHOW);
      SetWindowPos(edit_, nullptr, addressRect_.x + S(10), addressRect_.y + S(6),
                   addressRect_.w - S(20), addressRect_.h - S(12), SWP_NOZORDER | SWP_NOACTIVATE);
    }
  }

  if (findEdit_) {
    if (findOn_ && !chromeHidden_) {
      ShowWindow(findEdit_, SW_SHOW);
      SetWindowPos(findEdit_, nullptr, S(12), findRect_.y + S(4), std::min(S(300), width - S(180)),
                   S(24), SWP_NOZORDER | SWP_NOACTIVATE);
    } else {
      ShowWindow(findEdit_, SW_HIDE);
    }
  }
}

void MainWindow::InvalidateChrome() {
  if (!hwnd_) return;
  RECT client{};
  GetClientRect(hwnd_, &client);
  RECT chrome = {0, 0, client.right, contentRect_.y};
  InvalidateRect(hwnd_, &chrome, FALSE);
}

void MainWindow::LoadWindowState() {
  bool ok = false;
  const std::string text = ReadFileUtf8(sessionPath_, &ok);
  if (!ok) return;
  const size_t at = text.find("win=");
  if (at == std::string::npos) return;

  int x = 0, y = 0, w = 0, h = 0, zoomed = 0;
  if (std::sscanf(text.c_str() + at, "win=%d,%d,%d,%d,%d", &x, &y, &w, &h, &zoomed) != 5) return;
  if (w < 480 || h < 320) return;

  const int virtualX = GetSystemMetrics(SM_XVIRTUALSCREEN);
  const int virtualY = GetSystemMetrics(SM_YVIRTUALSCREEN);
  const int virtualW = GetSystemMetrics(SM_CXVIRTUALSCREEN);
  const int virtualH = GetSystemMetrics(SM_CYVIRTUALSCREEN);
  if (x + w < virtualX || y + h < virtualY || x > virtualX + virtualW || y > virtualY + virtualH)
    return;

  startRect_ = RECT{x, y, x + w, y + h};
  hasWindowState_ = true;
  startMaximized_ = zoomed != 0;
  SetWindowPos(hwnd_, nullptr, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
}

void MainWindow::SaveWindowState(std::string* out) {
  if (!out || !hwnd_) return;
  WINDOWPLACEMENT placement{};
  placement.length = sizeof(placement);
  if (!GetWindowPlacement(hwnd_, &placement)) return;
  const RECT rect = placement.rcNormalPosition;
  const int zoomed = placement.showCmd == SW_SHOWMAXIMIZED ? 1 : 0;
  char buffer[128];
  std::snprintf(buffer, sizeof(buffer), "win=%ld,%ld,%ld,%ld,%d\n",
                static_cast<long>(rect.left), static_cast<long>(rect.top),
                static_cast<long>(rect.right - rect.left),
                static_cast<long>(rect.bottom - rect.top), zoomed);
  *out += buffer;
}

// ------------------------------------------------------------------ painting

void MainWindow::Paint() {
  PAINTSTRUCT ps{};
  HDC dc = BeginPaint(hwnd_, &ps);
  RECT client{};
  GetClientRect(hwnd_, &client);

  HDC mem = CreateCompatibleDC(dc);
  HBITMAP bmp = CreateCompatibleBitmap(dc, std::max(1L, client.right), std::max(1L, client.bottom));
  HGDIOBJ old = SelectObject(mem, bmp);

  FillRectColor(mem, client, palette_.bg);
  DrawTabStrip(mem);
  DrawToolbar(mem);
  DrawFindBar(mem);
  DrawToast(mem);

  if (tabs_.empty()) {
    TextIn(mem, fontBold_, lastError_.empty() ? palette_.dim : palette_.danger,
           lastError_.empty() ? std::wstring(L"Starting For4er...") : lastError_,
           RECT{0, contentRect_.y + S(24), client.right, client.bottom}, DT_CENTER | DT_TOP);
  }

  BitBlt(dc, 0, 0, client.right, client.bottom, mem, 0, 0, SRCCOPY);
  SelectObject(mem, old);
  DeleteObject(bmp);
  DeleteDC(mem);
  EndPaint(hwnd_, &ps);
}

void MainWindow::DrawTabStrip(HDC dc) {
  if (chromeHidden_) return;
  const RECT strip{0, 0, contentRect_.Right(), S(38)};
  FillRectColor(dc, strip, palette_.chrome);

  for (size_t i = 0; i < tabs_.size(); ++i) {
    if (draggingTab_ && static_cast<int>(i) == dragTabIndex_) continue;
    const Tab& tab = *tabs_[i];
    const bool active = tab.id == activeId_;
    const RECT r = MakeRect(tab.rect.x, tab.rect.y, tab.rect.w, tab.rect.h);
    if (active) {
      FillRound(dc, r, S(10), palette_.tabActive);
      const RECT line = MakeRect(r.left + S(12), r.bottom - S(1), r.right - r.left - S(24), S(2));
      FillRectColor(dc, line, palette_.accent);
    } else if (hoverTab_ == static_cast<int>(i)) {
      FillRound(dc, r, S(10), palette_.tabHover);
    }

    RECT textRect = r;
    textRect.left += S(12);
    textRect.right -= S(34);

    const RECT tile =
        MakeRect(textRect.left, r.top + ((r.bottom - r.top) - S(16)) / 2, S(16), S(16));
    if (tab.favicon) {
      DrawIconEx(dc, tile.left, tile.top, tab.favicon, S(16), S(16), 0, nullptr, DI_NORMAL);
    } else {
      const std::wstring host = Utf8ToWide(f4::HostOf(WideToUtf8(tab.url)));
      wchar_t initial = L'\u2022';
      for (wchar_t c : host) {
        if (std::iswalnum(c)) {
          initial = static_cast<wchar_t>(std::towupper(c));
          break;
        }
      }
      FillRound(dc, tile, S(4),
                ToColor(f4::ColorForText(host.empty() ? WideToUtf8(tab.url) : WideToUtf8(host))));
      TextIn(dc, fontSmall_, RGB(255, 255, 255), std::wstring(1, initial), tile,
             DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    textRect.left += S(22);

    if (tab.muted) {
      const int mx = textRect.left + S(2);
      const int my = r.top + (r.bottom - r.top) / 2;
      const int radius = S(4);
      HPEN pen = CreatePen(PS_SOLID, std::max(1, S(1)), palette_.dim);
      HGDIOBJ oldPen = SelectObject(dc, pen);
      HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(NULL_BRUSH));
      Ellipse(dc, mx - radius, my - radius, mx + radius, my + radius);
      MoveToEx(dc, mx - radius, my + radius, nullptr);
      LineTo(dc, mx + radius, my - radius);
      SelectObject(dc, oldBrush);
      SelectObject(dc, oldPen);
      DeleteObject(pen);
      textRect.left += S(14);
    }

    std::wstring title = tab.title.empty() ? L"New tab" : tab.title;
    if (tab.parked) title += L"  |";
    TextIn(dc, active ? fontBold_ : fontUi_, active ? palette_.text : palette_.dim, title, textRect,
           DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    if (hoverClose_ == static_cast<int>(i) || active) {
      const RECT c = MakeRect(tab.closeRect.x, tab.closeRect.y, tab.closeRect.w, tab.closeRect.h);
      if (hoverClose_ == static_cast<int>(i)) FillRound(dc, c, S(8), palette_.line);
      const int cx = tab.closeRect.x + tab.closeRect.w / 2;
      const int cy = tab.closeRect.y + tab.closeRect.h / 2;
      const int d = S(4);
      HPEN pen = CreatePen(PS_SOLID, std::max(1, S(1)),
                           hoverClose_ == static_cast<int>(i) ? palette_.text : palette_.dim);
      HGDIOBJ oldPen = SelectObject(dc, pen);
      MoveToEx(dc, cx - d, cy - d, nullptr);
      LineTo(dc, cx + d, cy + d);
      MoveToEx(dc, cx + d, cy - d, nullptr);
      LineTo(dc, cx - d, cy + d);
      SelectObject(dc, oldPen);
      DeleteObject(pen);
    }
  }

  if (draggingTab_ && dragTabIndex_ >= 0 &&
      dragTabIndex_ < static_cast<int>(tabs_.size())) {
    const Tab& tab = *tabs_[static_cast<size_t>(dragTabIndex_)];
    const int x = tab.rect.x + dragOffsetX_;
    const RECT floating = MakeRect(x, tab.rect.y, tab.rect.w, tab.rect.h);
    FillRound(dc, floating, S(10), palette_.tabActive);
    StrokeRound(dc, floating, S(10), palette_.accent, std::max(1, S(1)));
    RECT label = floating;
    label.left += S(12);
    label.right -= S(12);
    TextIn(dc, fontBold_, palette_.text, tab.title.empty() ? L"New tab" : tab.title, label,
           DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
  }

  if (hoverPlus_) FillRound(dc, MakeRect(plusRect_.x, plusRect_.y, plusRect_.w, plusRect_.h),
                            S(8), palette_.tabHover);
  {
    const int cx = plusRect_.x + plusRect_.w / 2;
    const int cy = plusRect_.y + plusRect_.h / 2;
    const int d = S(5);
    HPEN pen = CreatePen(PS_SOLID, std::max(1, S(1)), hoverPlus_ ? palette_.text : palette_.dim);
    HGDIOBJ oldPen = SelectObject(dc, pen);
    MoveToEx(dc, cx - d, cy, nullptr);
    LineTo(dc, cx + d, cy);
    MoveToEx(dc, cx, cy - d, nullptr);
    LineTo(dc, cx, cy + d);
    SelectObject(dc, oldPen);
    DeleteObject(pen);
  }

  FillRectColor(dc, MakeRect(0, strip.bottom - 1, strip.right, 1), palette_.line);
}

void MainWindow::DrawButton(HDC dc, int which, const Rect& r, bool enabled) {
  const RECT box = MakeRect(r.x, r.y, r.w, r.h);
  if (hoverBtn_ == which && enabled) FillRound(dc, box, S(8), palette_.tabHover);
  const COLORREF color = enabled ? palette_.text : palette_.line;
  HPEN pen = CreatePen(PS_SOLID, std::max(1, S(2)), color);
  HGDIOBJ oldPen = SelectObject(dc, pen);
  HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(NULL_BRUSH));

  const int cx = r.x + r.w / 2;
  const int cy = r.y + r.h / 2;
  const int u = S(5);
  switch (which) {
    case kBack:
      MoveToEx(dc, cx + u / 2, cy - u, nullptr);
      LineTo(dc, cx - u / 2, cy);
      LineTo(dc, cx + u / 2, cy + u);
      break;
    case kForward:
      MoveToEx(dc, cx - u / 2, cy - u, nullptr);
      LineTo(dc, cx + u / 2, cy);
      LineTo(dc, cx - u / 2, cy + u);
      break;
    case kReload: {
      Arc(dc, cx - u, cy - u, cx + u, cy + u, cx + u, cy - u, cx, cy - u);
      POINT tri[3] = {{cx + u, cy - u - S(1)},
                      {cx + u - S(4), cy - u - S(1)},
                      {cx + u, cy - u + S(3)}};
      HBRUSH brush = CreateSolidBrush(color);
      HGDIOBJ oldb = SelectObject(dc, brush);
      Polygon(dc, tri, 3);
      SelectObject(dc, oldb);
      DeleteObject(brush);
      break;
    }
    case kHome: {
      POINT roof[3] = {{cx - u - S(1), cy}, {cx, cy - u - S(1)}, {cx + u + S(1), cy}};
      Polyline(dc, roof, 3);
      MoveToEx(dc, cx - u + S(1), cy - S(1), nullptr);
      LineTo(dc, cx - u + S(1), cy + u);
      LineTo(dc, cx + u - S(1), cy + u);
      LineTo(dc, cx + u - S(1), cy - S(1));
      break;
    }
    case kStar: {
      POINT points[10];
      const double radius = u + S(1);
      for (int i = 0; i < 10; ++i) {
        const double angle = -3.14159265358979 / 2.0 + i * 3.14159265358979 / 5.0;
        const double r = (i % 2 == 0) ? radius : radius * 0.45;
        points[i] = POINT{cx + static_cast<LONG>(std::cos(angle) * r),
                          cy + static_cast<LONG>(std::sin(angle) * r)};
      }
      if (ActiveIsBookmarked()) {
        HBRUSH fill = CreateSolidBrush(palette_.accent);
        HGDIOBJ oldFill = SelectObject(dc, fill);
        Polygon(dc, points, 10);
        SelectObject(dc, oldFill);
        DeleteObject(fill);
      } else {
        Polyline(dc, points, 10);
        MoveToEx(dc, points[9].x, points[9].y, nullptr);
        LineTo(dc, points[0].x, points[0].y);
      }
      break;
    }
    case kDownloads: {
      MoveToEx(dc, cx, cy - u, nullptr);
      LineTo(dc, cx, cy + u / 2);
      MoveToEx(dc, cx - u / 2, cy, nullptr);
      LineTo(dc, cx, cy + u / 2 + S(1));
      LineTo(dc, cx + u / 2, cy);
      MoveToEx(dc, cx - u, cy + u + S(2), nullptr);
      LineTo(dc, cx + u, cy + u + S(2));
      break;
    }
    case kHistory: {
      Ellipse(dc, cx - u, cy - u, cx + u, cy + u);
      MoveToEx(dc, cx, cy, nullptr);
      LineTo(dc, cx, cy - u + S(2));
      MoveToEx(dc, cx, cy, nullptr);
      LineTo(dc, cx + u - S(2), cy);
      break;
    }
    case kBookmarks: {
      POINT ribbon[5] = {{cx - u + S(1), cy - u - S(1)},
                         {cx + u - S(1), cy - u - S(1)},
                         {cx + u - S(1), cy + u + S(1)},
                         {cx, cy + u - S(2)},
                         {cx - u + S(1), cy + u + S(1)}};
      Polyline(dc, ribbon, 5);
      MoveToEx(dc, ribbon[4].x, ribbon[4].y, nullptr);
      LineTo(dc, ribbon[0].x, ribbon[0].y);
      break;
    }
    case kMenu: {
      HBRUSH dot = CreateSolidBrush(color);
      HGDIOBJ oldFill = SelectObject(dc, dot);
      for (int dy : {-u, 0, u}) {
        const int r = std::max(1, S(2));
        Ellipse(dc, cx - r, cy + dy - r, cx + r, cy + dy + r);
      }
      SelectObject(dc, oldFill);
      DeleteObject(dot);
      break;
    }
    default:
      break;
  }
  SelectObject(dc, oldBrush);
  SelectObject(dc, oldPen);
  DeleteObject(pen);
}

void MainWindow::DrawToolbar(HDC dc) {
  if (chromeHidden_) return;
  const RECT bar{0, S(38), contentRect_.Right(),
                 contentRect_.y - (toastOn_ ? S(28) : 0) - (findOn_ ? S(32) : 0)};
  FillRectColor(dc, bar, palette_.chrome);

  Tab* tab = ActiveTab();
  bool canBack = false, canForward = false;
  if (tab && tab->webview) {
    BOOL b = FALSE, f = FALSE;
    tab->webview->get_CanGoBack(&b);
    tab->webview->get_CanGoForward(&f);
    canBack = b != FALSE;
    canForward = f != FALSE;
  }
  DrawButton(dc, kBack, btnRect_[kBack], canBack || hoverBtn_ == kBack);
  DrawButton(dc, kForward, btnRect_[kForward], canForward || hoverBtn_ == kForward);
  DrawButton(dc, kReload, btnRect_[kReload], true);
  DrawButton(dc, kHome, btnRect_[kHome], true);
  DrawButton(dc, kStar, btnRect_[kStar], true);
  DrawButton(dc, kDownloads, btnRect_[kDownloads], true);
  DrawButton(dc, kHistory, btnRect_[kHistory], true);
  DrawButton(dc, kBookmarks, btnRect_[kBookmarks], true);
  DrawButton(dc, kMenu, btnRect_[kMenu], true);

  const int pending = ActiveDownloads();
  if (pending > 0) {
    const Rect& r = btnRect_[kDownloads];
    HBRUSH dot = CreateSolidBrush(palette_.accent);
    HGDIOBJ oldBrush = SelectObject(dc, dot);
    HGDIOBJ oldPen = SelectObject(dc, GetStockObject(NULL_PEN));
    Ellipse(dc, r.x + r.w - S(10), r.y + S(3), r.x + r.w - S(4), r.y + S(9));
    SelectObject(dc, oldPen);
    SelectObject(dc, oldBrush);
    DeleteObject(dot);
  }

  const RECT field = MakeRect(addressRect_.x, addressRect_.y, addressRect_.w, addressRect_.h);
  FillRound(dc, field, S(9), palette_.field);
  const bool editing = edit_ && GetFocus() == edit_;
  StrokeRound(dc, field, S(9), editing ? palette_.accent : palette_.line, std::max(1, S(1)));

  const RECT pill = MakeRect(gameRect_.x, gameRect_.y, gameRect_.w, gameRect_.h);
  if (gameActive_) {
    FillRound(dc, pill, S(9), RGB(38, 30, 64));
    StrokeRound(dc, pill, S(9), palette_.accent, std::max(1, S(1)));
    TextIn(dc, fontSmall_, RGB(190, 176, 255), L"GAME", pill,
           DT_CENTER | DT_VCENTER | DT_SINGLELINE);
  } else {
    if (hoverGame_) FillRound(dc, pill, S(9), palette_.tabHover);
    StrokeRound(dc, pill, S(9), palette_.line, 1);
    TextIn(dc, fontSmall_, palette_.dim, L"GAME", pill, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
  }

  std::wstring hud = Utf8ToWide(f4::FormatBytes(metrics_.privateBytes)) + L"  |  " +
                     Utf8ToWide(f4::FormatPercent(metrics_.cpuPercent));
  if (pending > 0) hud += L"  |  " + std::to_wstring(pending) + L" downloading";
  if (parkedCount_ > 0) hud += L"  |  " + std::to_wstring(parkedCount_) + L" parked";
  TextIn(dc, fontSmall_, palette_.dim, hud, MakeRect(hudRect_.x, hudRect_.y, hudRect_.w, hudRect_.h),
         DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

  FillRectColor(dc, MakeRect(0, bar.bottom - 1, bar.right, 1),
                (tab && tab->loading) ? palette_.accent : palette_.line);
}

void MainWindow::DrawToast(HDC dc) {
  if (!toastOn_ || chromeHidden_) return;
  const RECT r = MakeRect(0, toastRect_.y, toastRect_.Right(), toastRect_.h);
  FillRectColor(dc, r, palette_.tabActive);
  FillRectColor(dc, MakeRect(0, r.top, S(3), r.bottom - r.top), palette_.accent);
  TextIn(dc, fontUi_, palette_.text, toastText_,
         MakeRect(S(14), r.top, r.right - S(20), r.bottom - r.top),
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

void MainWindow::DrawFindBar(HDC dc) {
  if (!findOn_ || chromeHidden_) return;
  const RECT bar{0, findRect_.y, findRect_.Right(), findRect_.y + findRect_.h};
  FillRectColor(dc, bar, palette_.chrome);

  const bool hasHits = findTotal_ > 0;
  const std::wstring label =
      hasHits ? std::to_wstring(findIndex_) + L"/" + std::to_wstring(findTotal_) : L"no matches";
  TextIn(dc, fontSmall_, hasHits ? palette_.dim : palette_.danger, label,
         MakeRect(S(324), bar.top, S(140), bar.bottom - bar.top),
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

  const int cx = findCloseRect_.x + findCloseRect_.w / 2;
  const int cy = findCloseRect_.y + findCloseRect_.h / 2;
  const int d = S(4);
  HPEN pen = CreatePen(PS_SOLID, std::max(1, S(1)), palette_.dim);
  HGDIOBJ oldPen = SelectObject(dc, pen);
  MoveToEx(dc, cx - d, cy - d, nullptr);
  LineTo(dc, cx + d, cy + d);
  MoveToEx(dc, cx + d, cy - d, nullptr);
  LineTo(dc, cx - d, cy + d);
  SelectObject(dc, oldPen);
  DeleteObject(pen);

  FillRectColor(dc, MakeRect(0, bar.bottom - 1, bar.right, 1), palette_.line);
}

void MainWindow::SetToast(const std::wstring& text, int ms) {  toastOn_ = true;
  toastText_ = text;
  toastUntil_ = GetTickCount64() + static_cast<ULONGLONG>(ms);
  Layout();
  ApplyBounds();
  InvalidateChrome();
}

}  // namespace f4w
