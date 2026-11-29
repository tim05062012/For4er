#include <cstdio>

#include "core/format.h"
#include "core/search.h"
#include "core/url.h"
#include "version.h"
#include "win/MainWindow.h"
#include "win/Image.h"
#include "win/Store.h"
#include "win/Text.h"
#include "win/WebView2Iids.h"

namespace f4w {
namespace {

// 1x1 PNG generated at build time; proves the favicon decode path works without a network.
bool FaviconDecodeSelfTest() {
  static const unsigned char kPng[] = {
      0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44,
      0x52, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x08, 0x06, 0x00, 0x00, 0x00, 0x1F,
      0x15, 0xC4, 0x89, 0x00, 0x00, 0x00, 0x01, 0x73, 0x52, 0x47, 0x42, 0x00, 0xAE, 0xCE, 0x1C,
      0xE9, 0x00, 0x00, 0x00, 0x04, 0x67, 0x41, 0x4D, 0x41, 0x00, 0x00, 0xB1, 0x8F, 0x0B, 0xFC,
      0x61, 0x05, 0x00, 0x00, 0x00, 0x09, 0x70, 0x48, 0x59, 0x73, 0x00, 0x00, 0x0E, 0xC3, 0x00,
      0x00, 0x0E, 0xC3, 0x01, 0xC7, 0x6F, 0xA8, 0x64, 0x00, 0x00, 0x00, 0x0D, 0x49, 0x44, 0x41,
      0x54, 0x18, 0x57, 0x63, 0xA8, 0x89, 0xF9, 0xFF, 0x1F, 0x00, 0x06, 0x06, 0x02, 0xD7, 0xD6,
      0xAA, 0x77, 0x42, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4E, 0x44, 0xAE, 0x42, 0x60, 0x82,
  };

  HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, sizeof(kPng));
  if (!memory) return false;
  void* target = GlobalLock(memory);
  if (!target) {
    GlobalFree(memory);
    return false;
  }
  memcpy(target, kPng, sizeof(kPng));
  GlobalUnlock(memory);

  IStream* stream = nullptr;
  if (FAILED(CreateStreamOnHGlobal(memory, TRUE, &stream)) || !stream) {
    GlobalFree(memory);
    return false;
  }
  HICON icon = DecodePngToIcon(stream, 16);
  stream->Release();
  if (!icon) return false;
  DestroyIcon(icon);
  return true;
}

}  // namespace

ComPtr<ICoreWebView2CookieManager> MainWindow::CookieManager() {
  ComPtr<ICoreWebView2CookieManager> out;
  Tab* tab = ActiveTab();
  if (!tab || !tab->webview) return out;
  ComPtr<ICoreWebView2_2> webview2;
  if (FAILED(tab->webview->QueryInterface(iid::ICoreWebView2_2,
                                          reinterpret_cast<void**>(webview2.GetAddressOf()))) ||
      !webview2)
    return out;
  webview2->get_CookieManager(out.GetAddressOf());
  return out;
}

void MainWindow::CountCookies(ICoreWebView2CookieManager* manager, const std::wstring& uri) {
  if (!manager) return;
  auto* handler = MakeHandler<ICoreWebView2GetCookiesCompletedHandler>(
      iid::ICoreWebView2GetCookiesCompletedHandler,
      [this](HRESULT hr, ICoreWebView2CookieList* list) -> HRESULT {
        UINT count = 0;
        if (SUCCEEDED(hr) && list) list->get_Count(&count);
        cookieCount_ = static_cast<int>(count);
        return S_OK;
      });
  manager->GetCookies(uri.c_str(), handler);
  handler->Release();
}

void MainWindow::StartSelftest(const std::wstring& outPath) {
  selftest_ = true;
  selftestOut_ = outPath;
  selftestPhase_ = 0;
  selftestPhaseAt_ = GetTickCount64();
}

void MainWindow::SelftestTick() {
  const ULONGLONG now = GetTickCount64();
  const ULONGLONG elapsed = now - selftestPhaseAt_;

  if (selftestPhase_ == 0) {
    if (!envReady_ && elapsed < 20000) return;
    if (!envReady_) {
      FinishSelftest(false, L"environment-timeout");
      return;
    }
    bool allReady = tabs_.size() >= 3;
    for (const auto& tab : tabs_)
      if (!tab->ready || !tab->navigated) allReady = false;
    if (!allReady && elapsed < 20000) return;
    if (!allReady) {
      FinishSelftest(false, L"tabs-not-ready");
      return;
    }
    selftestPhase_ = 1;
    selftestPhaseAt_ = now;
    return;
  }

  if (selftestPhase_ == 1) {
    // Fire real settings changes through the same web-message path the UI uses, while the
    // initial tab is still alive, then give the host time to apply and persist them.
    if (Tab* tab = ActiveTab()) {
      if (tab->webview) {
        tab->webview->ExecuteScript(L"chrome.webview.postMessage('f4:set:theme=abyss')", nullptr);
        tab->webview->ExecuteScript(L"chrome.webview.postMessage('f4:set:engine=google')", nullptr);
      }
    }
    selftestPhase_ = 2;
    selftestPhaseAt_ = now;
    return;
  }

  if (selftestPhase_ == 2) {
    if (elapsed < 900) return;

    // Measure steady state before the lifecycle churn below distorts the numbers.
    SampleMetrics();
    reportMetrics_ = metrics_;

    auto check = [this](bool ok) {
      ++checksTotal_;
      if (ok) ++checksPassed_;
    };

    // Settings round trip: page JS -> postMessage -> ApplySetting -> config file -> theme.
    check(cfg_.theme == "abyss");
    check(GetRValue(palette_.accent) == 0x22 && GetGValue(palette_.accent) == 0xD3);
    check(cfg_.searchEngine == "google");
    check(f4::EffectiveSearchTemplate(cfg_).find("google.com") != std::string::npos);
    bool fileOk = false;
    const std::string saved = ReadFileUtf8(configPath_, &fileOk);
    check(fileOk && saved.find("theme=abyss") != std::string::npos &&
          saved.find("engine=google") != std::string::npos);

    // Storage round trip: a visited URL ends up in history.tsv.
    if (Tab* tab = ActiveTab()) {
      const std::wstring savedUrl = tab->url;
      tab->url = L"https://example.com/selftest";
      RecordHistory(*tab);
      tab->url = savedUrl;
    }
    SaveHistory();
    bool historyFileOk = false;
    const std::string historyFile = ReadFileUtf8(Paths().dataRoot + L"\\history.tsv", &historyFileOk);
    check(historyFileOk && historyFile.find("selftest") != std::string::npos);

    // Bookmarks: toggle on, verify file + star state, toggle off.
    if (Tab* tab = ActiveTab()) {
      const std::wstring savedUrl = tab->url;
      const std::wstring savedTitle = tab->title;
      tab->url = L"https://example.com/bookmark-test";
      tab->title = L"Bookmark test";
      ToggleBookmarkForActive();
      bool bookmarkFileOk = false;
      const std::string bookmarkFile =
          ReadFileUtf8(Paths().dataRoot + L"\\bookmarks.tsv", &bookmarkFileOk);
      check(ActiveIsBookmarked());
      check(bookmarkFileOk && bookmarkFile.find("bookmark-test") != std::string::npos);
      ToggleBookmarkForActive();
      check(!ActiveIsBookmarked());
      tab->url = savedUrl;
      tab->title = savedTitle;
    }

    // Favicons are PNG; verify the decoder independently of any site.
    check(FaviconDecodeSelfTest());

    // Lifecycle paths that no pure unit test can reach.
    int navigated = 0;
    bool sawTitle = false;
    for (const auto& tab : tabs_) {
      if (tab->navigated) ++navigated;
      if (!tab->title.empty() && tab->title != L"New tab") sawTitle = true;
    }
    check(navigated == static_cast<int>(tabs_.size()));
    check(sawTitle);

    const size_t beforeOpen = tabs_.size();
    AddTab(L"for4er://about", true);
    check(tabs_.size() == beforeOpen + 1);

    const uint64_t previousActive = activeId_;
    SelectTab(0);
    check(activeId_ != previousActive);

    const size_t beforeClose = tabs_.size();
    if (!tabs_.empty()) {
      const uint64_t victim = tabs_.back()->id;
      CloseTab(victim);
      check(tabs_.size() == beforeClose - 1);
      check(FindTab(victim) == nullptr);
    }

    ReplaceTabs({L"for4er://newtab", L"for4er://stats"});
    check(tabs_.size() == 2);

    f4::GameRule rule;
    rule.exePattern = "selftest";
    rule.label = "Selftest";
    EnterGameMode(rule);
    check(gameActive_);
    check(parkedCount_ >= 1);
    ExitGameMode();
    check(!gameActive_);
    check(parkedCount_ == 0);

    // Toolbar buttons open the internal pages (same path as clicking them).
    const size_t beforePages = tabs_.size();
    OpenInternalPage(L"for4er://downloads");
    check(tabs_.size() == beforePages + 1);
    check(ActiveTab() != nullptr &&
          f4::InternalPage(WideToUtf8(ActiveTab()->url)) == "downloads");

    selftestPhase_ = 3;
    selftestPhaseAt_ = now;
    return;
  }

  if (selftestPhase_ == 3) {
    if (elapsed < 500) return;
    // Find in page against a controlled document, driven through the real find bar.
    if (Tab* tab = ActiveTab()) {
      if (tab->webview) {
        tab->webview->NavigateToString(
            L"<html><body><p>needle one</p><p>needle two</p></body></html>");
      }
    }
    selftestPhase_ = 4;
    selftestPhaseAt_ = now;
    return;
  }

  if (selftestPhase_ == 4) {
    if (elapsed < 400) return;
    ShowFind(true);
    if (findEdit_) SetWindowTextW(findEdit_, L"needle");
    selftestPhase_ = 5;
    selftestPhaseAt_ = now;
    return;
  }

  if (selftestPhase_ == 5) {
    if (elapsed < 700) return;
    ++checksTotal_;
    if (findTotal_ == 2 && findIndex_ == 1) ++checksPassed_;
    ShowFind(false);

    // Cookie round trip through the real cookie manager: add, count, clear, count.
    ComPtr<ICoreWebView2CookieManager> manager = CookieManager();
    if (manager) {
      ComPtr<ICoreWebView2Cookie> cookie;
      if (SUCCEEDED(manager->CreateCookie(L"f4selftest", L"1", L"for4er.test", L"/",
                                          cookie.GetAddressOf())) &&
          cookie) {
        manager->AddOrUpdateCookie(cookie.Get());
      }
      CountCookies(manager.Get(), L"https://for4er.test/");
    }
    selftestPhase_ = 6;
    selftestPhaseAt_ = now;
    return;
  }

  if (selftestPhase_ == 6) {
    if (elapsed < 500) return;
    ++checksTotal_;
    if (cookieCount_ >= 1) ++checksPassed_;

    ComPtr<ICoreWebView2CookieManager> manager = CookieManager();
    if (manager) {
      manager->DeleteAllCookies();
      CountCookies(manager.Get(), L"https://for4er.test/");
    }
    selftestPhase_ = 7;
    selftestPhaseAt_ = now;
    return;
  }

  if (selftestPhase_ == 7) {
    if (elapsed < 500) return;
    ++checksTotal_;
    if (cookieCount_ == 0) ++checksPassed_;

    // Extension manager round trip against a generated fixture.
    const std::wstring fixture = TempDir() + L"\\For4er-selftest-ext";
    EnsureDirectory(fixture);
    WriteFileUtf8(fixture + L"\\manifest.json",
                  R"({"manifest_version":3,"name":"For4er Selftest","version":"1.0","permissions":["storage"]})");
    InstallExtension(fixture);

    selftestPhase_ = 8;
    selftestPhaseAt_ = now;
    return;
  }

  if (selftestPhase_ == 8) {
    if (elapsed < 1800) return;
    ++checksTotal_;
    if (extensions_.size() == 1 && !extensions_.front().id.empty()) ++checksPassed_;
    if (!extensions_.empty()) RemoveExtension(extensions_.front().id);
    selftestPhase_ = 9;
    selftestPhaseAt_ = now;
    return;
  }

  if (selftestPhase_ == 9) {
    if (elapsed < 900) return;
    ++checksTotal_;
    if (extensions_.empty()) ++checksPassed_;
    FinishSelftest(true, checksPassed_ == checksTotal_ ? L"ok" : L"checks-failed");
  }
}

void MainWindow::FinishSelftest(bool ok, const std::wstring& detail) {
  selftestOk_ = ok && checksPassed_ == checksTotal_ && checksTotal_ > 0;
  const f4::SystemSample& sample = reportMetrics_.processCount > 0 ? reportMetrics_ : metrics_;
  int ready = 0;
  for (const auto& tab : tabs_)
    if (tab->ready) ++ready;

  wchar_t json[1024];
  swprintf(json, 1024,
           L"{\"ok\":%s,\"detail\":\"%s\",\"version\":\"%s\",\"tabs\":%d,\"ready\":%d,"
           L"\"checks\":%d,\"checksPassed\":%d,\"readyMs\":%d,\"envMs\":%d,\"workingSetBytes\":%llu,"
           L"\"privateBytes\":%llu,\"cpuPercent\":%.1f,\"processes\":%d,\"engine\":\"%s\"}",
           selftestOk_ ? L"true" : L"false", detail.c_str(),
           Utf8ToWide(FOR4ER_VERSION).c_str(), static_cast<int>(tabs_.size()), ready,
           checksTotal_, checksPassed_, firstReadyMs_, envReadyMs_,
           static_cast<unsigned long long>(sample.workingSetBytes),
           static_cast<unsigned long long>(sample.privateBytes), sample.cpuPercent,
           sample.processCount, api_.RuntimeVersion().c_str());
  WriteFileUtf8(selftestOut_, WideToUtf8(json));

  selftest_ = false;
  selftestPhase_ = 3;
  if (hwnd_) DestroyWindow(hwnd_);
}

}  // namespace f4w
