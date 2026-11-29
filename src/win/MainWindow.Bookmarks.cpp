#include <cstdio>
#include <memory>

#include "core/bookmarks.h"
#include "core/url.h"
#include "version.h"
#include "win/MainWindow.h"
#include "win/Store.h"
#include "win/Text.h"
#include "win/Update.h"
#include "win/WebView2Iids.h"

namespace f4w {
namespace {

std::wstring BookmarksPath() { return Paths().dataRoot + L"\\bookmarks.tsv"; }

std::wstring JsonEscape(std::wstring text) {
  for (wchar_t& c : text)
    if (c == L'"' || c == L'\\') c = L'\'';
  return text;
}

}  // namespace

void MainWindow::LoadBookmarks() {
  bool ok = false;
  const std::string text = ReadFileUtf8(BookmarksPath(), &ok);
  if (!ok) return;
  bookmarks_ = f4::ParseHistory(text);
  if (bookmarks_.size() > 1000) bookmarks_.resize(1000);
}

void MainWindow::SaveBookmarks() {
  WriteFileUtf8(BookmarksPath(), f4::SerializeHistory(bookmarks_));
}

bool MainWindow::ActiveIsBookmarked() {
  Tab* tab = ActiveTab();
  if (!tab) return false;
  return f4::IsBookmarked(bookmarks_, WideToUtf8(tab->url));
}

void MainWindow::ToggleBookmarkForActive() {
  Tab* tab = ActiveTab();
  if (!tab || tab->url.empty()) return;
  const std::string url = WideToUtf8(tab->url);
  if (url.rfind("http", 0) != 0 && !f4::IsInternalUrl(url)) return;

  f4::HistoryEntry entry;
  entry.timeMs = NowUnixMs();
  entry.url = url;
  entry.title = WideToUtf8(tab->title.empty() ? tab->url : tab->title);

  const bool added = f4::ToggleBookmark(&bookmarks_, std::move(entry));
  SaveBookmarks();
  SetToast(added ? L"Bookmark added" : L"Bookmark removed", 1500);
  InvalidateChrome();
}

void MainWindow::ClearCookies() {
  Tab* tab = ActiveTab();
  if (!tab || !tab->webview) return;

  ComPtr<ICoreWebView2_2> webview2;
  if (FAILED(tab->webview->QueryInterface(iid::ICoreWebView2_2,
                                          reinterpret_cast<void**>(webview2.GetAddressOf()))) ||
      !webview2) {
    SetToast(L"Cookie manager is unavailable in this runtime.", 2500);
    return;
  }

  ComPtr<ICoreWebView2CookieManager> manager;
  if (FAILED(webview2->get_CookieManager(manager.GetAddressOf())) || !manager) {
    SetToast(L"Cookie manager is unavailable in this runtime.", 2500);
    return;
  }

  manager->DeleteAllCookies();
  SetToast(L"Cookies cleared", 2000);
  PostNotice(*tab, L"Cookies cleared.");
}

void MainWindow::ClearCache() {
  Tab* tab = ActiveTab();
  if (!tab || !tab->webview) return;

  auto* handler = MakeHandler<ICoreWebView2CallDevToolsProtocolMethodCompletedHandler>(
      iid::ICoreWebView2CallDevToolsProtocolMethodCompletedHandler,
      [](HRESULT, LPCWSTR) -> HRESULT { return S_OK; });
  const HRESULT hr =
      tab->webview->CallDevToolsProtocolMethod(L"Network.clearBrowserCache", L"{}", handler);
  handler->Release();

  if (FAILED(hr)) {
    SetToast(L"Could not clear the cache.", 2500);
    return;
  }
  SetToast(L"Cache cleared", 2000);
  PostNotice(*tab, L"Cache cleared.");
}

void MainWindow::PostNotice(Tab& tab, const std::wstring& text) {
  if (!tab.webview) return;
  wchar_t json[512];
  swprintf(json, 512, L"{\"f4notice\":\"%s\"}", JsonEscape(text).c_str());
  tab.webview->PostWebMessageAsJson(json);
}

void MainWindow::ClearCookiesForHost(const std::wstring& host) {
  if (host.empty()) return;
  ComPtr<ICoreWebView2CookieManager> manager = CookieManager();
  if (!manager) return;

  const std::wstring uri = L"https://" + host + L"/";
  auto* handler = MakeHandler<ICoreWebView2GetCookiesCompletedHandler>(
      iid::ICoreWebView2GetCookiesCompletedHandler,
      [manager](HRESULT hr, ICoreWebView2CookieList* list) -> HRESULT {
        if (FAILED(hr) || !list) return S_OK;
        UINT count = 0;
        if (FAILED(list->get_Count(&count))) return S_OK;
        for (UINT i = 0; i < count; ++i) {
          ComPtr<ICoreWebView2Cookie> cookie;
          if (SUCCEEDED(list->GetValueAtIndex(i, cookie.GetAddressOf())) && cookie)
            manager->DeleteCookie(cookie.Get());
        }
        return S_OK;
      });
  manager->GetCookies(uri.c_str(), handler);
  handler->Release();
}

void MainWindow::ApplyForgetSites() {
  for (const std::string& site : cfg_.forgetSites) ClearCookiesForHost(Utf8ToWide(site));
}

void MainWindow::CheckForUpdates() {
  if (updateThread_.joinable()) updateThread_.join();
  SetToast(L"Checking for updates...", 2000);

  const std::wstring current = Utf8ToWide(FOR4ER_VERSION);
  updateThread_ = std::thread([this, current]() {
    auto* info = new UpdateInfo(CheckLatestRelease(current));
    if (!PostMessageW(hwnd_, kMsgUpdate, 0, reinterpret_cast<LPARAM>(info))) delete info;
  });
}

void MainWindow::HandleUpdateResult(void* raw) {
  std::unique_ptr<UpdateInfo> info(static_cast<UpdateInfo*>(raw));
  if (!info) return;
  if (!info->ok) {
    SetToast(L"Update check failed: " + info->error, 3000);
    return;
  }
  if (info->newer) {
    SetToast(L"For4er " + info->latest + L" is available", 4000);
    OpenInShell(info->url);
  } else {
    SetToast(L"For4er is up to date (" + Utf8ToWide(FOR4ER_VERSION) + L")", 2500);
  }
}

}  // namespace f4w
