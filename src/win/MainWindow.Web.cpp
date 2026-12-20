#include <objbase.h>
#include <shellapi.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "core/bookmarks.h"
#include "core/downloads.h"
#include "core/search.h"
#include "core/url.h"
#include "version.h"
#include "win/DefaultBrowser.h"
#include "win/InternalPages.h"
#include "win/Image.h"
#include "win/MainWindow.h"
#include "win/SteamScan.h"
#include "win/Store.h"
#include "win/Text.h"
#include "win/Trace.h"
#include "win/Trace.h"
#include "win/WebView2Iids.h"

namespace f4w {
namespace {

template <class Sender, class Handler, class F>
void AddHandler(Sender* sender,
                HRESULT (STDMETHODCALLTYPE Sender::*add)(Handler*, EventRegistrationToken*),
                const GUID& iid, F&& fn) {
  Handler* handler = MakeHandler<Handler>(iid, std::forward<F>(fn));
  EventRegistrationToken token{};
  (sender->*add)(handler, &token);
  handler->Release();
}

ComPtr<ICoreWebView2_4> AsV4(ICoreWebView2* wv) {
  ComPtr<ICoreWebView2_4> out;
  if (wv) wv->QueryInterface(iid::ICoreWebView2_4, reinterpret_cast<void**>(out.GetAddressOf()));
  return out;
}

}  // namespace

void MainWindow::CreateEnvironment() {
  std::wstring error;
  if (!api_.Load(&error)) {
    lastError_ = L"WebView2 runtime missing.\nInstall Microsoft Edge WebView2 Runtime, then restart.";
    if (selftest_) FinishSelftest(false, L"webview2-loader-missing");
    InvalidateChrome();
    return;
  }
  if (api_.RuntimeVersion() == L"unknown") {
    lastError_ =
        L"Microsoft Edge WebView2 Runtime is not installed.\n"
        L"Get it from https://go.microsoft.com/fwlink/p/?LinkId=2124703 and run For4er again.";
    if (selftest_) FinishSelftest(false, L"webview2-runtime-missing");
    InvalidateChrome();
    return;
  }

  envHandler_ = MakeHandler<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
      iid::ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler,
      [this](HRESULT hr, ICoreWebView2Environment* env) -> HRESULT {
        if (env) env->AddRef();
        PostMessageW(hwnd_, kMsgEnvReady, static_cast<WPARAM>(hr), reinterpret_cast<LPARAM>(env));
        return S_OK;
      });

  HRESULT hr = api_.CreateEnvironment(Paths().userData, envHandler_);
  {
    char buf[160];
    std::snprintf(buf, sizeof(buf), "CreateEnvironment hr=0x%08lX userData=%s",
                  static_cast<unsigned long>(hr), WideToUtf8(Paths().userData).c_str());
    Trace(buf);
  }
  if (FAILED(hr)) {
    wchar_t buf[128];
    swprintf(buf, 128, L"Could not start the browser engine (0x%08lX).",
             static_cast<unsigned long>(hr));
    lastError_ = buf;
    if (selftest_) FinishSelftest(false, L"environment-create-failed");
    InvalidateChrome();
  }
}

void MainWindow::OnEnvironmentReady(HRESULT hr, ICoreWebView2Environment* env) {
  {
    char buf[128];
    std::snprintf(buf, sizeof(buf), "OnEnvironmentReady hr=0x%08lX env=%p",
                  static_cast<unsigned long>(hr), static_cast<void*>(env));
    Trace(buf);
  }
  if (envHandler_) {
    envHandler_->Release();
    envHandler_ = nullptr;
  }
  if (FAILED(hr) || !env) {
    wchar_t buf[160];
    swprintf(buf, 160, L"Browser engine failed to start (0x%08lX).",
             static_cast<unsigned long>(hr));
    lastError_ = buf;
    if (selftest_) FinishSelftest(false, L"environment-callback-failed");
    InvalidateChrome();
    return;
  }
  env_ = env;
  envReady_ = true;
  envReadyMs_ = static_cast<int>(GetTickCount64() - createdAt_);

  if (selftest_) {
    AddTab(L"for4er://newtab", false);
    AddTab(L"for4er://stats", false);
    AddTab(L"for4er://about", false);
    SelectTab(0);
    UpdateWindowTitle();
    InvalidateChrome();
    return;
  }

  // Unclean exit: offer the previous session instead of restoring it silently.
  if (uncleanStart_) {
    std::vector<std::wstring> urls = LoadSession();
    if (!urls.empty()) {
      pendingRestore_ = urls;
      AddTab(L"for4er://restore", false);
      SelectTab(0);
      UpdateWindowTitle();
      InvalidateChrome();
      return;
    }
  }

  std::vector<std::wstring> urls;
  if (cfg_.restoreSession) urls = LoadSession();
  if (urls.empty()) urls.push_back(Utf8ToWide(cfg_.homepage));
  for (const std::wstring& url : urls) AddTab(url, false);
  if (!tabs_.empty()) SelectTab(0);

  UpdateWindowTitle();
  InvalidateChrome();
}

// ------------------------------------------------------------------ tabs

MainWindow::Tab* MainWindow::FindTab(uint64_t id) {
  for (auto& tab : tabs_)
    if (tab->id == id) return tab.get();
  return nullptr;
}

MainWindow::Tab* MainWindow::ActiveTab() { return FindTab(activeId_); }

int MainWindow::IndexOf(uint64_t id) const {
  for (size_t i = 0; i < tabs_.size(); ++i)
    if (tabs_[i]->id == id) return static_cast<int>(i);
  return -1;
}

std::vector<std::wstring> MainWindow::TabUrls() const {
  std::vector<std::wstring> urls;
  for (const auto& tab : tabs_)
    if (!tab->url.empty()) urls.push_back(tab->url);
  return urls;
}

void MainWindow::AddTab(const std::wstring& url, bool activate) {
  auto tab = std::make_shared<Tab>();
  tab->id = nextTabId_++;
  tab->url = url;
  tab->title = L"New tab";
  const std::string utf8 = WideToUtf8(url);
  if (f4::IsInternalUrl(utf8)) {
    const std::string page = f4::InternalPage(utf8);
    if (page == "settings") tab->title = L"Settings";
    else if (page == "about") tab->title = L"About For4er";
    else if (page == "stats") tab->title = L"Live usage";
  }
  tabs_.push_back(tab);
  createQueue_.push_back(tab->id);
  if (activate) activeId_ = tab->id;
  Layout();
  InvalidateChrome();
  PumpTabQueue();
}

void MainWindow::ReplaceTabs(const std::vector<std::wstring>& urls) {
  CloseAllTabs();
  std::vector<std::wstring> list = urls;
  if (list.empty()) list.push_back(Utf8ToWide(cfg_.homepage));
  for (size_t i = 0; i < list.size(); ++i) AddTab(list[i], i == 0);
  if (!tabs_.empty()) SelectTab(0);
}

void MainWindow::PumpTabQueue() {
  if (creatingTab_ || !envReady_ || createQueue_.empty()) return;
  const uint64_t id = createQueue_.front();
  createQueue_.pop_front();

  if (!FindTab(id)) {
    PumpTabQueue();
    return;
  }

  creatingTab_ = true;
  if (controllerHandler_) {
    controllerHandler_->Release();
    controllerHandler_ = nullptr;
  }
  controllerHandler_ = MakeHandler<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
      iid::ICoreWebView2CreateCoreWebView2ControllerCompletedHandler,
      [this, id](HRESULT hr, ICoreWebView2Controller* controller) -> HRESULT {
        if (controller) controller->AddRef();
        PostMessageW(hwnd_, kMsgTabReady, static_cast<WPARAM>(id),
                     reinterpret_cast<LPARAM>(controller));
        return S_OK;
      });

  HRESULT hr = env_->CreateCoreWebView2Controller(hwnd_, controllerHandler_);
  if (FAILED(hr)) {
    creatingTab_ = false;
    wchar_t buf[128];
    swprintf(buf, 128, L"Tab failed to open (0x%08lX).", static_cast<unsigned long>(hr));
    lastError_ = buf;
    InvalidateChrome();
  }
}

void MainWindow::OnControllerReady(uint64_t id, ICoreWebView2Controller* controller) {
  if (controllerHandler_) {
    controllerHandler_->Release();
    controllerHandler_ = nullptr;
  }
  creatingTab_ = false;

  Tab* tab = FindTab(id);
  if (!tab) {
    if (controller) controller->Close();
    PumpTabQueue();
    return;
  }
  if (!controller) {
    PumpTabQueue();
    return;
  }

  tab->controller = controller;
  controller->get_CoreWebView2(tab->webview.GetAddressOf());
  if (tab->webview) {
    ICoreWebView2* raw = nullptr;
    if (SUCCEEDED(tab->webview->QueryInterface(iid::ICoreWebView2_19, reinterpret_cast<void**>(&raw))) &&
        raw) {
      tab->web19.Attach(static_cast<ICoreWebView2_19*>(raw));
    }
    raw = nullptr;
    if (SUCCEEDED(tab->webview->QueryInterface(iid::ICoreWebView2_8, reinterpret_cast<void**>(&raw))) &&
        raw) {
      tab->web8.Attach(static_cast<ICoreWebView2_8*>(raw));
    }
    raw = nullptr;
    if (SUCCEEDED(tab->webview->QueryInterface(iid::ICoreWebView2_15,
                                               reinterpret_cast<void**>(&raw))) &&
        raw) {
      tab->web15.Attach(static_cast<ICoreWebView2_15*>(raw));
    }
    WireTab(id);
    tab->ready = true;
    Navigate(*tab, tab->url);

  }

  controller->put_Bounds(Rc(contentRect_));
  if (tab->lastActiveMs == 0) tab->lastActiveMs = GetTickCount64();
  if (firstReadyMs_ < 0) firstReadyMs_ = static_cast<int>(GetTickCount64() - createdAt_);
  if (!forgetApplied_) {
    forgetApplied_ = true;
    ApplyForgetSites();
  }
  if (!extensionsSynced_) SyncExtensions();
  RefreshTabVisibility();
  Layout();
  ApplyBounds();
  UpdateAddressBar();
  PumpTabQueue();
}

void MainWindow::WireTab(uint64_t id) {
  Tab* tab = FindTab(id);
  if (!tab || !tab->webview) return;
  ICoreWebView2* wv = tab->webview.Get();
  ICoreWebView2Controller* ctrl = tab->controller.Get();

  if (ICoreWebView2Settings* settings = nullptr;
      SUCCEEDED(wv->get_Settings(&settings)) && settings) {
    settings->put_IsStatusBarEnabled(FALSE);
    settings->put_AreDevToolsEnabled(TRUE);
    settings->put_AreDefaultContextMenusEnabled(TRUE);
    settings->put_IsZoomControlEnabled(TRUE);
    settings->Release();
  }

  if (tab->web15) {
    AddHandler(tab->web15.Get(), &ICoreWebView2_15::add_FaviconChanged,
               iid::ICoreWebView2FaviconChangedEventHandler,
               [this, id](ICoreWebView2*, IUnknown*) -> HRESULT {
                 RequestFavicon(id);
                 return S_OK;
               });
  }

  AddHandler(wv, &ICoreWebView2::add_DocumentTitleChanged,
             iid::ICoreWebView2DocumentTitleChangedEventHandler,
             [this, id](ICoreWebView2*, IUnknown*) -> HRESULT {
               Tab* t = FindTab(id);
               if (!t) return S_OK;
               LPWSTR title = nullptr;
               if (SUCCEEDED(t->webview->get_DocumentTitle(&title)) && title) {
                 t->title = title;
                 CoTaskMemFree(title);
               }
               if (id == activeId_) UpdateWindowTitle();
               InvalidateChrome();
               return S_OK;
             });

  AddHandler(wv, &ICoreWebView2::add_SourceChanged, iid::ICoreWebView2SourceChangedEventHandler,
             [this, id](ICoreWebView2*, ICoreWebView2SourceChangedEventArgs*) -> HRESULT {
               Tab* t = FindTab(id);
               if (!t) return S_OK;
               LPWSTR uri = nullptr;
               if (SUCCEEDED(t->webview->get_Source(&uri)) && uri) {
                 t->url = uri;
                 CoTaskMemFree(uri);
               }
               if (id == activeId_) UpdateAddressBar();
               return S_OK;
             });

  AddHandler(wv, &ICoreWebView2::add_NavigationStarting,
             iid::ICoreWebView2NavigationStartingEventHandler,
             [this, id](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs*) -> HRESULT {
               if (Tab* t = FindTab(id)) {
                 t->loading = true;
                 if (id == activeId_ && toastOn_ && !gameActive_) {
                   toastOn_ = false;
                   Layout();
                   ApplyBounds();
                 }
               }
               InvalidateChrome();
               return S_OK;
             });

  AddHandler(wv, &ICoreWebView2::add_NavigationCompleted,
             iid::ICoreWebView2NavigationCompletedEventHandler,
             [this, id](ICoreWebView2*, ICoreWebView2NavigationCompletedEventArgs*) -> HRESULT {
               Tab* t = FindTab(id);
               if (!t) return S_OK;
               t->loading = false;
               t->navigated = true;
               RecordHistory(*t);
               if (id == activeId_) UpdateAddressBar();
               InvalidateChrome();
               return S_OK;
             });

  AddHandler(wv, &ICoreWebView2::add_NewWindowRequested,
             iid::ICoreWebView2NewWindowRequestedEventHandler,
             [this](ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs* args) -> HRESULT {
               LPWSTR uri = nullptr;
               if (args && SUCCEEDED(args->get_Uri(&uri)) && uri) {
                 AddTab(uri, true);
                 CoTaskMemFree(uri);
                 args->put_Handled(TRUE);
               }
               return S_OK;
             });

  AddHandler(wv, &ICoreWebView2::add_ContainsFullScreenElementChanged,
             iid::ICoreWebView2ContainsFullScreenElementChangedEventHandler,
             [this](ICoreWebView2* sender, IUnknown*) -> HRESULT {
               BOOL full = FALSE;
               if (sender) sender->get_ContainsFullScreenElement(&full);
               const bool wantHidden = full != FALSE;
               if (wantHidden != chromeHidden_) {
                 chromeHidden_ = wantHidden;
                 Layout();
                 ApplyBounds();
                 InvalidateChrome();
               }
               return S_OK;
             });

  AddHandler(wv, &ICoreWebView2::add_PermissionRequested,
             iid::ICoreWebView2PermissionRequestedEventHandler,
             [this](ICoreWebView2*, ICoreWebView2PermissionRequestedEventArgs* args) -> HRESULT {
               if (!args) return S_OK;
               COREWEBVIEW2_PERMISSION_KIND kind = COREWEBVIEW2_PERMISSION_KIND_UNKNOWN_PERMISSION;
               args->get_PermissionKind(&kind);
               if (gameActive_ && cfg_.dndInGameMode &&
                   kind == COREWEBVIEW2_PERMISSION_KIND_NOTIFICATIONS) {
                 args->put_State(COREWEBVIEW2_PERMISSION_STATE_DENY);
               }
               return S_OK;
             });

  AddHandler(wv, &ICoreWebView2::add_ProcessFailed,
             iid::ICoreWebView2ProcessFailedEventHandler,
             [this](ICoreWebView2*, ICoreWebView2ProcessFailedEventArgs*) -> HRESULT {
               SetToast(L"A tab stopped responding and was recovered.");
               return S_OK;
             });

  AddHandler(wv, &ICoreWebView2::add_WebMessageReceived,
             iid::ICoreWebView2WebMessageReceivedEventHandler,
             [this, id](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* args) -> HRESULT {
               LPWSTR message = nullptr;
               if (args && SUCCEEDED(args->TryGetWebMessageAsString(&message)) && message) {
                 OnInternalMessage(id, message);
                 CoTaskMemFree(message);
               }
               return S_OK;
             });

  if (ctrl) {
    AddHandler(ctrl, &ICoreWebView2Controller::add_AcceleratorKeyPressed,
               iid::ICoreWebView2AcceleratorKeyPressedEventHandler,
               [this](ICoreWebView2Controller*,
                      ICoreWebView2AcceleratorKeyPressedEventArgs* args) -> HRESULT {
                 if (!args) return S_OK;
                 COREWEBVIEW2_KEY_EVENT_KIND kind = COREWEBVIEW2_KEY_EVENT_KIND_KEY_DOWN;
                 args->get_KeyEventKind(&kind);
                 if (kind == COREWEBVIEW2_KEY_EVENT_KIND_KEY_UP ||
                     kind == COREWEBVIEW2_KEY_EVENT_KIND_SYSTEM_KEY_UP)
                   return S_OK;
                 UINT vk = 0;
                 args->get_VirtualKey(&vk);
                 const bool ctrlDown = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
                 const bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                 const bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
                 bool handled = false;
                 HandleAccelerator(static_cast<int>(vk), ctrlDown, shift, alt, &handled);
                 if (handled) args->put_Handled(TRUE);
                 return S_OK;
               });
  }

  if (ComPtr<ICoreWebView2_4> wv4 = AsV4(wv)) {
    AddHandler(wv4.Get(), &ICoreWebView2_4::add_DownloadStarting,
               iid::ICoreWebView2DownloadStartingEventHandler,
               [this](ICoreWebView2*, ICoreWebView2DownloadStartingEventArgs* args) -> HRESULT {
                 if (!args) return S_OK;

                 LPWSTR path = nullptr;
                 args->get_ResultFilePath(&path);
                 std::wstring file = path ? path : L"";
                 if (path) CoTaskMemFree(path);

                 f4::DownloadRecord record;
                 record.timeMs = NowUnixMs();
                 record.path = WideToUtf8(file);
                 const size_t slash = file.find_last_of(L"\\/");
                 record.name = WideToUtf8(slash == std::wstring::npos ? file : file.substr(slash + 1));
                 record.state = "in progress";
                 f4::UpsertDownload(&downloads_, record);
                 SaveDownloads();

                 const bool quiet = gameActive_ && cfg_.dndInGameMode;
                 if (!quiet && !file.empty())
                   SetToast(L"Downloading " + Utf8ToWide(record.name));

                 ComPtr<ICoreWebView2DownloadOperation> operation;
                 if (SUCCEEDED(args->get_DownloadOperation(operation.GetAddressOf())) && operation) {
                   downloadOps_.emplace_back(file, operation);
                   AddHandler(operation.Get(), &ICoreWebView2DownloadOperation::add_StateChanged,
                              iid::ICoreWebView2StateChangedEventHandler,
                              [this, file](ICoreWebView2DownloadOperation* sender,
                                           IUnknown*) -> HRESULT {
                                COREWEBVIEW2_DOWNLOAD_STATE state =
                                    COREWEBVIEW2_DOWNLOAD_STATE_IN_PROGRESS;
                                INT64 received = 0, total = 0;
                                sender->get_State(&state);
                                sender->get_BytesReceived(&received);
                                sender->get_TotalBytesToReceive(&total);
                                UpdateDownload(file, state, received, total);
                                return S_OK;
                              });
                 }
                 return S_OK;
               });
  }

  ComPtr<ICoreWebView2_24> wv24;
  if (SUCCEEDED(wv->QueryInterface(iid::ICoreWebView2_24,
                                   reinterpret_cast<void**>(wv24.GetAddressOf()))) &&
      wv24) {
    AddHandler(wv24.Get(), &ICoreWebView2_24::add_NotificationReceived,
               iid::ICoreWebView2NotificationReceivedEventHandler,
               [this](ICoreWebView2*, ICoreWebView2NotificationReceivedEventArgs* args) -> HRESULT {
                 if (args && gameActive_ && cfg_.dndInGameMode) args->put_Handled(TRUE);
                 return S_OK;
               });
  }
}

void MainWindow::RequestFavicon(uint64_t id) {
  Tab* tab = FindTab(id);
  if (!tab || !tab->web15) return;

  LPWSTR uri = nullptr;
  if (FAILED(tab->web15->get_FaviconUri(&uri)) || !uri) return;
  const std::wstring value(uri);
  CoTaskMemFree(uri);
  if (value.empty() || value == tab->faviconUri) return;
  tab->faviconUri = value;

  auto* handler = MakeHandler<ICoreWebView2GetFaviconCompletedHandler>(
      iid::ICoreWebView2GetFaviconCompletedHandler,
      [this, id](HRESULT hr, IStream* stream) -> HRESULT {
        Tab* t = FindTab(id);
        if (!t) return S_OK;
        if (SUCCEEDED(hr) && stream) {
          HICON icon = DecodePngToIcon(stream, 16);
          if (icon) {
            if (t->favicon) DestroyIcon(t->favicon);
            t->favicon = icon;
            InvalidateChrome();
          }
        }
        return S_OK;
      });
  tab->web15->GetFavicon(COREWEBVIEW2_FAVICON_IMAGE_FORMAT_PNG, handler);
  handler->Release();
}

void MainWindow::SetDownloadState(const std::wstring& path, const char* state) {
  for (f4::DownloadRecord& record : downloads_) {
    if (lstrcmpiW(Utf8ToWide(record.path).c_str(), path.c_str()) != 0) continue;
    record.state = state;
    SaveDownloads();
    return;
  }
}

void MainWindow::UpdateDownload(const std::wstring& path, COREWEBVIEW2_DOWNLOAD_STATE state,
                                int64_t received, int64_t total) {
  const std::wstring target = path;
  for (f4::DownloadRecord& record : downloads_) {
    if (lstrcmpiW(Utf8ToWide(record.path).c_str(), target.c_str()) != 0) continue;
    if (received > 0) record.received = static_cast<uint64_t>(received);
    if (total > 0) record.total = static_cast<uint64_t>(total);
    // Paused/cancelled are our own states; do not let the enum overwrite them.
    if (record.state != "paused" && record.state != "cancelled") {
      switch (state) {
        case COREWEBVIEW2_DOWNLOAD_STATE_COMPLETED: record.state = "completed"; break;
        case COREWEBVIEW2_DOWNLOAD_STATE_INTERRUPTED: record.state = "interrupted"; break;
        default: record.state = "in progress"; break;
      }
    }
    SaveDownloads();
    return;
  }
}

void MainWindow::LoadDownloads() {
  bool ok = false;
  const std::string text = ReadFileUtf8(Paths().dataRoot + L"\\downloads.tsv", &ok);
  if (!ok) return;
  downloads_ = f4::ParseDownloads(text);
  // Nothing is actually downloading at startup: stale "in progress" records are dead.
  for (f4::DownloadRecord& record : downloads_)
    if (record.state == "in progress") record.state = "interrupted";
}

void MainWindow::SaveDownloads() {
  WriteFileUtf8(Paths().dataRoot + L"\\downloads.tsv", f4::SerializeDownloads(downloads_));
}

void MainWindow::Navigate(Tab& tab, const std::wstring& url) {
  tab.url = url;
  if (!tab.webview) return;
  const std::string utf8 = WideToUtf8(url);
  if (f4::IsInternalUrl(utf8)) {
    PageContext ctx;
    ctx.cfg = &cfg_;
    ctx.configPath = configPath_;
    ctx.engineVersion = api_.RuntimeVersion();
    ctx.version = Utf8ToWide(FOR4ER_VERSION);
    ctx.dataRoot = Paths().dataRoot;
    ctx.portable = Paths().portable;
    ctx.history = &history_;
    ctx.bookmarks = &bookmarks_;
    ctx.restoreTabs = static_cast<int>(pendingRestore_.size());
    std::vector<DownloadView> downloadViews;
    downloadViews.reserve(downloads_.size());
    for (const f4::DownloadRecord& record : downloads_) {
      downloadViews.push_back({Utf8ToWide(record.name), Utf8ToWide(record.path),
                               Utf8ToWide(record.state), record.received, record.total});
    }
    ctx.downloads = &downloadViews;
    ctx.extensions = &extensions_;
    ctx.extensionsSupported = ExtensionsSupported();
    std::wstring html = BuildInternalPage(f4::InternalPage(utf8), ctx);
    tab.webview->NavigateToString(html.c_str());
  } else {
    tab.webview->Navigate(url.c_str());
  }
  UpdateAddressBar();
}

void MainWindow::NavigateAddress(const std::wstring& input) {
  const f4::AddressTarget target =
      f4::ResolveAddress(WideToUtf8(input), f4::EffectiveSearchTemplate(cfg_));
  const std::wstring url = Utf8ToWide(target.url);
  if (Tab* tab = ActiveTab()) Navigate(*tab, url);
  else AddTab(url);
}

void MainWindow::SelectTab(size_t index) {
  if (index >= tabs_.size()) return;
  activeId_ = tabs_[index]->id;
  tabs_[index]->lastActiveMs = GetTickCount64();
  RefreshTabVisibility();
  Layout();
  ApplyBounds();
  UpdateAddressBar();
  UpdateWindowTitle();
  InvalidateChrome();
}

void MainWindow::CloseTab(uint64_t id) {
  const int index = IndexOf(id);
  if (index < 0) return;
  if (!tabs_[index]->url.empty()) {
    closedTabs_.push_back(tabs_[index]->url);
    if (closedTabs_.size() > 10) closedTabs_.erase(closedTabs_.begin());
  }
  if (tabs_[index]->favicon) DestroyIcon(tabs_[index]->favicon);
  if (tabs_[index]->controller) tabs_[index]->controller->Close();
  tabs_.erase(tabs_.begin() + index);
  createQueue_.erase(std::remove(createQueue_.begin(), createQueue_.end(), id), createQueue_.end());

  if (activeId_ == id) {
    activeId_ = 0;
    if (!tabs_.empty())
      activeId_ = tabs_[std::min<size_t>(static_cast<size_t>(index), tabs_.size() - 1)]->id;
    else
      AddTab(Utf8ToWide(cfg_.homepage));
  }
  RefreshTabVisibility();
  Layout();
  ApplyBounds();
  UpdateAddressBar();
  UpdateWindowTitle();
  InvalidateChrome();
}

void MainWindow::CloseAllTabs() {
  for (auto& tab : tabs_) {
    if (tab->favicon) DestroyIcon(tab->favicon);
    if (tab->controller) tab->controller->Close();
  }
  tabs_.clear();
  createQueue_.clear();
  activeId_ = 0;
  creatingTab_ = false;
}

void MainWindow::RefreshTabVisibility() {
  for (auto& tab : tabs_) {
    if (!tab->controller) continue;
    tab->controller->put_IsVisible(tab->id == activeId_ ? TRUE : FALSE);
  }

  // Game mode parks every background tab. Outside game mode only the active tab is
  // woken; idle tabs stay parked so the auto-discard sweep can keep saving memory.
  for (auto& tab : tabs_) {
    if (tab->web8) tab->web8->put_IsMuted((tab->muted || gameActive_) ? TRUE : FALSE);
  }
  if (gameActive_ && cfg_.suspendBackground) {
    for (auto& tab : tabs_)
      if (tab->id != activeId_) SetParked(*tab, true);
  } else if (!gameActive_) {
    if (Tab* active = ActiveTab()) SetParked(*active, false);
  }

  parkedCount_ = 0;
  for (auto& tab : tabs_)
    if (tab->parked) ++parkedCount_;
}

void MainWindow::ApplyBounds() {
  for (auto& tab : tabs_) {
    if (!tab->controller) continue;
    tab->controller->put_Bounds(Rc(contentRect_));
  }
}

void MainWindow::SetParked(Tab& tab, bool parked) {
  tab.parked = parked;
  if (!tab.web19) return;
  tab.web19->put_MemoryUsageTargetLevel(parked ? COREWEBVIEW2_MEMORY_USAGE_TARGET_LEVEL_LOW
                                               : COREWEBVIEW2_MEMORY_USAGE_TARGET_LEVEL_NORMAL);
}

void MainWindow::CommitAddress() {
  wchar_t buf[4096]{};
  if (edit_) GetWindowTextW(edit_, buf, static_cast<int>(std::size(buf)));
  if (buf[0] == 0) {
    CancelAddress();
    return;
  }
  NavigateAddress(buf);
  if (Tab* tab = ActiveTab())
    if (tab->controller) tab->controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
}

void MainWindow::CancelAddress() {
  if (Tab* tab = ActiveTab()) {
    if (edit_) SetWindowTextW(edit_, tab->url.c_str());
    if (tab->controller) tab->controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
  }
}

void MainWindow::UpdateAddressBar() {
  if (!edit_) return;
  Tab* tab = ActiveTab();
  if (!tab) return;
  if (GetFocus() == edit_) return;  // don't fight the user mid-edit
  SetWindowTextW(edit_, tab->url.c_str());
  InvalidateChrome();
}

void MainWindow::UpdateWindowTitle() {
  if (!hwnd_) return;
  Tab* tab = ActiveTab();
  const std::wstring title = (tab && !tab->title.empty()) ? tab->title : L"For4er";
  SetWindowTextW(hwnd_, (title + L" — For4er").c_str());
}

void MainWindow::OnInternalMessage(uint64_t tabId, const std::wstring& msg) {
  if (msg.rfind(L"f4:stats", 0) == 0) {
    if (Tab* tab = FindTab(tabId)) PushStatsTo(*tab);
    return;
  }
  if (msg.rfind(L"f4:find:", 0) == 0) {
    const std::wstring rest = msg.substr(8);
    const size_t colon = rest.find(L':');
    if (colon != std::wstring::npos) {
      findTotal_ = _wtoi(rest.substr(0, colon).c_str());
      findIndex_ = _wtoi(rest.substr(colon + 1).c_str());
      InvalidateChrome();
    }
    return;
  }
  if (msg == L"f4:clearhistory") {
    ClearHistory();
    if (Tab* tab = FindTab(tabId)) PostNotice(*tab, L"History cleared.");
    return;
  }
  if (msg.rfind(L"f4:bookmark:del:", 0) == 0) {
    f4::RemoveBookmark(&bookmarks_, WideToUtf8(msg.substr(16)));
    SaveBookmarks();
    if (Tab* tab = FindTab(tabId)) {
      if (f4::InternalPage(WideToUtf8(tab->url)) == "bookmarks") Navigate(*tab, tab->url);
    }
    InvalidateChrome();
    return;
  }
  if (msg == L"f4:restore") {
    if (!pendingRestore_.empty()) {
      const std::vector<std::wstring> urls = pendingRestore_;
      pendingRestore_.clear();
      ReplaceTabs(urls);
    }
    return;
  }
  if (msg == L"f4:discard") {
    pendingRestore_.clear();
    DeleteFileW(Paths().session.c_str());
    ReplaceTabs({Utf8ToWide(cfg_.homepage)});
    return;
  }
  if (msg.rfind(L"f4:dl:", 0) == 0) {
    const std::wstring rest = msg.substr(6);
    const size_t colon = rest.find(L':');
    if (colon != std::wstring::npos) {
      const std::wstring action = rest.substr(0, colon);
      const std::wstring path = rest.substr(colon + 1);
      for (auto& [opPath, operation] : downloadOps_) {
        if (lstrcmpiW(opPath.c_str(), path.c_str()) != 0 || !operation) continue;
        if (action == L"pause") {
          operation->Pause();
          SetDownloadState(path, "paused");
        } else if (action == L"resume") {
          operation->Resume();
          SetDownloadState(path, "in progress");
        } else if (action == L"cancel") {
          operation->Cancel();
          SetDownloadState(path, "cancelled");
        }
        break;
      }
      if (Tab* tab = FindTab(tabId)) {
        if (f4::InternalPage(WideToUtf8(tab->url)) == "downloads") Navigate(*tab, tab->url);
      }
    }
    return;
  }
  if (msg.rfind(L"f4:ext:", 0) == 0) {
    const std::wstring rest = msg.substr(7);
    const size_t colon = rest.find(L':');
    if (colon != std::wstring::npos) {
      const std::wstring action = rest.substr(0, colon);
      const std::wstring value = rest.substr(colon + 1);
      if (action == L"add") InstallExtension(value);
      else if (action == L"enable") SetExtensionEnabled(WideToUtf8(value), true);
      else if (action == L"disable") SetExtensionEnabled(WideToUtf8(value), false);
      else if (action == L"remove") RemoveExtension(WideToUtf8(value));
    }
    return;
  }
  if (msg.rfind(L"f4:clearsite:", 0) == 0) {
    const std::wstring host = msg.substr(14);
    ClearCookiesForHost(host);
    if (Tab* tab = FindTab(tabId)) PostNotice(*tab, L"Cookies cleared for " + host);
    return;
  }
  if (msg.rfind(L"f4:forget:", 0) == 0) {
    if (cfg_.AddForgetSite(WideToUtf8(msg.substr(10)))) SaveConfig();
    if (Tab* tab = FindTab(tabId)) {
      if (f4::InternalPage(WideToUtf8(tab->url)) == "settings") Navigate(*tab, tab->url);
    }
    return;
  }
  if (msg.rfind(L"f4:forgetdel:", 0) == 0) {
    if (cfg_.RemoveForgetSite(WideToUtf8(msg.substr(13)))) SaveConfig();
    if (Tab* tab = FindTab(tabId)) {
      if (f4::InternalPage(WideToUtf8(tab->url)) == "settings") Navigate(*tab, tab->url);
    }
    return;
  }
  if (msg == L"f4:clearcookies") {
    ClearCookies();
    return;
  }
  if (msg == L"f4:clearcache") {
    ClearCache();
    return;
  }
  if (msg.rfind(L"f4:showpath:", 0) == 0) {
    const std::wstring args = L"/select,\"" + msg.substr(12) + L"\"";
    ShellExecuteW(hwnd_, L"open", L"explorer.exe", args.c_str(), nullptr, SW_SHOWNORMAL);
    return;
  }
  if (msg.rfind(L"f4:openpath:", 0) == 0) {
    OpenInShell(msg.substr(11));
    return;
  }
  if (msg == L"f4:steamscan") {
    int added = 0;
    for (const SteamSuggestion& suggestion : ScanSteamLibrary()) {
      bool exists = false;
      for (const f4::GameRule& rule : cfg_.games) {
        if (f4::ToLowerAscii(rule.exePattern) == f4::ToLowerAscii(suggestion.exe)) {
          exists = true;
          break;
        }
      }
      if (exists) continue;
      cfg_.games.push_back({suggestion.exe, "", suggestion.name});
      ++added;
    }
    if (added > 0) SaveConfig();
    if (Tab* tab = FindTab(tabId)) PostSaved(*tab, "", added);
    return;
  }
  if (msg.rfind(L"f4:set:", 0) == 0) {
    const std::wstring rest = msg.substr(7);
    const size_t eq = rest.find(L'=');
    if (eq != std::wstring::npos)
      ApplySettingFromUi(WideToUtf8(rest.substr(0, eq)), WideToUtf8(rest.substr(eq + 1)), tabId);
    return;
  }
  if (msg.rfind(L"f4:search:", 0) == 0) {
    NavigateAddress(msg.substr(10));
    return;
  }
  if (msg.rfind(L"f4:goto:", 0) == 0) {
    NavigateAddress(msg.substr(8));
    return;
  }
  if (msg == L"f4:openconfig") {
    OpenInShell(configPath_);
    return;
  }
  if (msg == L"f4:reload") {
    bool ok = false;
    const std::string text = ReadFileUtf8(configPath_, &ok);
    if (ok) {
      std::vector<std::string> warnings;
      cfg_ = f4::Config::Parse(text, &warnings);
      ApplyTheme();
      SetTimer(hwnd_, kTimerGame, static_cast<UINT>(cfg_.pollMs), nullptr);
      SetToast(warnings.empty() ? L"Settings reloaded."
                                : L"Settings reloaded with " + std::to_wstring(warnings.size()) +
                                      L" warning(s).");
      InvalidateChrome();
      if (Tab* tab = FindTab(tabId)) PostSaved(*tab, "");
    }
    return;
  }
}

// ------------------------------------------------------------------ commands

void MainWindow::GoBack() {
  if (Tab* tab = ActiveTab())
    if (tab->webview) tab->webview->GoBack();
}

void MainWindow::GoForward() {
  if (Tab* tab = ActiveTab())
    if (tab->webview) tab->webview->GoForward();
}

void MainWindow::Reload() {
  Tab* tab = ActiveTab();
  if (!tab || !tab->webview) return;
  if (tab->loading) tab->webview->Stop();
  else tab->webview->Reload();
}

void MainWindow::GoHome() {
  if (Tab* tab = ActiveTab()) Navigate(*tab, Utf8ToWide(cfg_.homepage));
}

void MainWindow::FocusAddress() {
  if (!edit_) return;
  SetFocus(edit_);
  SendMessageW(edit_, EM_SETSEL, 0, -1);
  InvalidateChrome();
}

void MainWindow::ToggleFullscreen() {
  chromeHidden_ = !chromeHidden_;
  Layout();
  ApplyBounds();
  InvalidateChrome();
  if (Tab* tab = ActiveTab())
    if (tab->controller) tab->controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
}

void MainWindow::NewTabCommand() { AddTab(Utf8ToWide(cfg_.homepage), true); }

void MainWindow::ReopenClosedTab() {
  if (closedTabs_.empty()) {
    SetToast(L"No recently closed tabs", 1500);
    return;
  }
  const std::wstring url = closedTabs_.back();
  closedTabs_.pop_back();
  AddTab(url, true);
}

void MainWindow::ToggleTabMute(uint64_t id) {
  Tab* tab = FindTab(id);
  if (!tab) return;
  tab->muted = !tab->muted;
  if (tab->web8) tab->web8->put_IsMuted((tab->muted || gameActive_) ? TRUE : FALSE);
  SetToast(tab->muted ? L"Tab muted" : L"Tab unmuted", 1200);
  InvalidateChrome();
}

void MainWindow::SetAsDefaultBrowser() {
  const std::wstring exe = ExeDir() + L"\\for4er.exe";
  if (!RegisterBrowserCapabilities(exe)) {
    SetToast(L"Could not register For4er as a browser", 3000);
    return;
  }
  SetToast(L"Pick For4er in the Windows default-apps page.", 5000);
  OpenDefaultAppsSettings();
}

void MainWindow::CycleTab(int delta) {
  if (tabs_.empty()) return;
  const int n = static_cast<int>(tabs_.size());
  int index = IndexOf(activeId_);
  index = (index + delta + n) % n;
  SelectTab(static_cast<size_t>(index));
}

void MainWindow::OpenInternalPage(const wchar_t* page) {
  if (!page) return;
  const std::wstring url = page;
  if (Tab* tab = ActiveTab()) {
    if (f4::InternalPage(WideToUtf8(tab->url)) == f4::InternalPage(WideToUtf8(url))) return;
  }
  AddTab(url, true);
}

int MainWindow::ActiveDownloads() const {
  int count = 0;
  for (const f4::DownloadRecord& record : downloads_)
    if (record.state == "in progress") ++count;
  return count;
}

void MainWindow::CopyToClipboard(const std::wstring& text) {
  if (!OpenClipboard(hwnd_)) return;
  EmptyClipboard();
  const size_t bytes = (text.size() + 1) * sizeof(wchar_t);
  if (HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes)) {
    if (void* target = GlobalLock(memory)) {
      memcpy(target, text.c_str(), bytes);
      GlobalUnlock(memory);
      SetClipboardData(CF_UNICODETEXT, memory);
    }
  }
  CloseClipboard();
}

void MainWindow::ShowMainMenu() {
  HMENU menu = CreatePopupMenu();
  if (!menu) return;
  AppendMenuW(menu, MF_STRING, kCmdHistory, L"History");
  AppendMenuW(menu, MF_STRING, kCmdBookmarks, L"Bookmarks");
  AppendMenuW(menu, MF_STRING, kCmdDownloads, L"Downloads");
  AppendMenuW(menu, MF_STRING, kCmdExtensions, L"Extensions");
  AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(menu, MF_STRING, kCmdSettings, L"Settings");
  AppendMenuW(menu, MF_STRING, kCmdAbout, L"About For4er");
  AppendMenuW(menu, MF_STRING, kCmdCheckUpdates, L"Check for updates");
  AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(menu, MF_STRING | (gameActive_ ? MF_CHECKED : 0), kCmdGameMode, L"Game mode");
  AppendMenuW(menu, MF_STRING, kCmdZoomReset, L"Reset zoom");
  AppendMenuW(menu, MF_STRING, kCmdDefaultBrowser, L"Set as default browser");
  AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(menu, MF_STRING, kCmdExit, L"Exit");

  POINT point{};
  GetCursorPos(&point);
  SetForegroundWindow(hwnd_);
  TrackPopupMenu(menu, TPM_RIGHTBUTTON, point.x, point.y, 0, hwnd_, nullptr);
  DestroyMenu(menu);
  PostMessageW(hwnd_, WM_NULL, 0, 0);
}

void MainWindow::ShowTabMenu() {
  if (!FindTab(contextTabId_)) return;
  HMENU menu = CreatePopupMenu();
  if (!menu) return;
  AppendMenuW(menu, MF_STRING, kCmdTabDuplicate, L"Duplicate tab");
  AppendMenuW(menu, MF_STRING, kCmdTabCopyUrl, L"Copy address");
  const bool muted = (FindTab(contextTabId_) && FindTab(contextTabId_)->muted);
  AppendMenuW(menu, MF_STRING | (muted ? MF_CHECKED : 0), kCmdTabMute,
              muted ? L"Unmute tab" : L"Mute tab");
  AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(menu, MF_STRING, kCmdTabClose, L"Close tab");
  AppendMenuW(menu, MF_STRING, kCmdTabCloseOthers, L"Close other tabs");

  POINT point{};
  GetCursorPos(&point);
  SetForegroundWindow(hwnd_);
  TrackPopupMenu(menu, TPM_RIGHTBUTTON, point.x, point.y, 0, hwnd_, nullptr);
  DestroyMenu(menu);
  PostMessageW(hwnd_, WM_NULL, 0, 0);
}

void MainWindow::OpenSettings() { OpenInternalPage(L"for4er://settings"); }

void MainWindow::AdjustZoom(double factor) {
  Tab* tab = ActiveTab();
  if (!tab || !tab->controller) return;
  double current = 1.0;
  tab->controller->get_ZoomFactor(&current);
  const double next = std::clamp(factor <= 0.0 ? 1.0 : current * factor, 0.25, 5.0);
  tab->controller->put_ZoomFactor(next);
  wchar_t buf[32];
  swprintf(buf, 32, L"%d%%", static_cast<int>(next * 100.0 + 0.5));
  SetToast(std::wstring(L"Zoom ") + buf, 1200);
}

void MainWindow::OpenDevTools() {
  if (Tab* tab = ActiveTab())
    if (tab->webview) tab->webview->OpenDevToolsWindow();
}

void MainWindow::HandleAccelerator(int vk, bool ctrl, bool shift, bool alt, bool* handled) {
  *handled = true;
  if (ctrl && !shift && !alt && vk == 'T') NewTabCommand();
  else if (ctrl && !shift && !alt && vk == 'W') CloseTab(activeId_);
  else if (ctrl && !shift && !alt && vk == 'L') FocusAddress();
  else if (ctrl && !shift && !alt && vk == 'F') ShowFind(true);
  else if (ctrl && !shift && !alt && vk == 'D') ToggleBookmarkForActive();
  else if (ctrl && !shift && !alt && vk == 'R') Reload();
  else if (!ctrl && !shift && !alt && vk == VK_F5) Reload();
  else if (ctrl && vk == VK_TAB) CycleTab(shift ? -1 : 1);
  else if (ctrl && shift && vk == 'T') ReopenClosedTab();
  else if (ctrl && !shift && vk >= '1' && vk <= '8') SelectTab(static_cast<size_t>(vk - '1'));
  else if (ctrl && !shift && vk == '9' && !tabs_.empty()) SelectTab(tabs_.size() - 1);
  else if (ctrl && vk == VK_OEM_COMMA) OpenSettings();
  else if (ctrl && !shift && (vk == VK_OEM_PLUS || vk == VK_ADD)) AdjustZoom(1.1);
  else if (ctrl && !shift && (vk == VK_OEM_MINUS || vk == VK_SUBTRACT)) AdjustZoom(1.0 / 1.1);
  else if (ctrl && !shift && vk == '0') AdjustZoom(0.0);
  else if (ctrl && shift && vk == 'G') ToggleManualGameMode();
  else if (ctrl && shift && vk == 'I') OpenDevTools();
  else if (alt && !ctrl && vk == VK_LEFT) GoBack();
  else if (alt && !ctrl && vk == VK_RIGHT) GoForward();
  else if (!ctrl && !alt && vk == VK_F11) ToggleFullscreen();
  else if (!ctrl && !alt && vk == VK_ESCAPE && chromeHidden_) ToggleFullscreen();
  else *handled = false;
}

// ------------------------------------------------------------------ session

std::vector<std::wstring> MainWindow::LoadSession() {
  std::vector<std::wstring> urls;
  bool ok = false;
  const std::string text = ReadFileUtf8(sessionPath_, &ok);
  if (!ok) return urls;

  size_t pos = 0;
  while (pos < text.size()) {
    const size_t nl = text.find('\n', pos);
    std::string line = text.substr(pos, (nl == std::string::npos ? text.size() : nl) - pos);
    pos = (nl == std::string::npos) ? text.size() : nl + 1;
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line.rfind("tab=", 0) != 0) continue;
    const std::string value = line.substr(4);
    if (value.empty()) continue;
    urls.push_back(Utf8ToWide(value));
  }
  return urls;
}

void MainWindow::SaveSession() {
  if (!cfg_.restoreSession) return;
  std::string out = "# For4er session. Delete this file to start clean.\n[session]\n";
  for (const auto& tab : tabs_) {
    if (tab->url.empty()) continue;
    if (f4::IsInternalUrl(WideToUtf8(tab->url))) continue;
    out += "tab=" + WideToUtf8(tab->url) + "\n";
  }
  SaveWindowState(&out);
  WriteFileUtf8(sessionPath_, out);
}

}  // namespace f4w
