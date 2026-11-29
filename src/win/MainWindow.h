#pragma once
#include <windows.h>

#include <WebView2.h>

#include <deque>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "core/config.h"
#include "core/downloads.h"
#include "core/game.h"
#include "core/history.h"
#include "core/metrics.h"
#include "win/Com.h"
#include "win/Extensions.h"
#include "win/InternalPages.h"
#include "win/WebHost.h"

namespace f4w {

class MainWindow {
 public:
  static MainWindow* Create(HINSTANCE hinst, f4::Config cfg, const std::wstring& configPath,
                            const std::wstring& sessionPath);

  ~MainWindow();

  HWND hwnd() const { return hwnd_; }
  void Show(int cmdShow);
  bool SelftestSucceeded() const { return selftestOk_; }

  // Opens a URL in a new tab, used by `for4er.exe --open <url>`.
  void OpenUrl(const std::wstring& url);

  // Opens internal tabs, samples real usage, writes a JSON report and quits.
  void StartSelftest(const std::wstring& outPath);

 private:
  enum Btn {
    kBack,
    kForward,
    kReload,
    kHome,
    kStar,
    kDownloads,
    kHistory,
    kBookmarks,
    kMenu,
    kBtnCount
  };

  enum : int {
    kCmdHistory = 2001,
    kCmdBookmarks,
    kCmdDownloads,
    kCmdExtensions,
    kCmdSettings,
    kCmdAbout,
    kCmdGameMode,
    kCmdZoomReset,
    kCmdCheckUpdates,
    kCmdExit,
    kCmdTabClose,
    kCmdTabCloseOthers,
    kCmdTabDuplicate,
    kCmdTabCopyUrl,
    kCmdTabMute,
    kCmdDefaultBrowser,
  };

  struct Rect {
    int x = 0, y = 0, w = 0, h = 0;
    bool Contains(int px, int py) const {
      return px >= x && py >= y && px < x + w && py < y + h;
    }
    int Right() const { return x + w; }
  };

  struct Tab {
    uint64_t id = 0;
    std::wstring url;
    std::wstring title = L"New tab";
    bool loading = false;
    bool ready = false;
    bool navigated = false;
    bool parked = false;
    bool muted = false;
    uint64_t lastActiveMs = 0;
    Rect rect;
    Rect closeRect;
    ComPtr<ICoreWebView2Controller> controller;
    ComPtr<ICoreWebView2> webview;
    ComPtr<ICoreWebView2_8> web8;
    ComPtr<ICoreWebView2_15> web15;
    ComPtr<ICoreWebView2_19> web19;
    HICON favicon = nullptr;
    std::wstring faviconUri;
  };

  MainWindow(HINSTANCE hinst, f4::Config cfg, std::wstring configPath, std::wstring sessionPath);

  bool CreateNativeWindow();
  void CreateFonts();

  static constexpr UINT kMsgEnvReady = WM_APP + 1;
  static constexpr UINT kMsgTabReady = WM_APP + 2;
  static constexpr UINT kMsgUpdate = WM_APP + 3;
  static constexpr UINT kTimerGame = 1;
  static constexpr UINT kTimerMetrics = 2;
  static constexpr UINT kTimerTick = 3;
  static constexpr UINT kTimerHousekeeping = 4;

  struct Palette {
    COLORREF bg = 0, chrome = 0, tabActive = 0, tabHover = 0, line = 0;
    COLORREF text = 0, dim = 0, accent = 0, field = 0, danger = 0;
    bool dark = true;
  };
  static LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
  static LRESULT CALLBACK EditProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
  LRESULT HandleMessage(UINT, WPARAM, LPARAM);

  static RECT Rc(const Rect& r) { return RECT{r.x, r.y, r.x + r.w, r.y + r.h}; }

  // --- environment / tabs
  void CreateEnvironment();
  void OnEnvironmentReady(HRESULT hr, ICoreWebView2Environment* env);
  void OnControllerReady(uint64_t id, ICoreWebView2Controller* controller);
  void PumpTabQueue();
  void AddTab(const std::wstring& url, bool activate = true);
  void ReplaceTabs(const std::vector<std::wstring>& urls);
  void WireTab(uint64_t id);
  void Navigate(Tab& tab, const std::wstring& url);
  void NavigateAddress(const std::wstring& input);
  void SelectTab(size_t index);
  void CloseTab(uint64_t id);
  void CloseAllTabs();
  void RefreshTabVisibility();
  void SetParked(Tab& tab, bool parked);
  void ApplyBounds();
  void CommitAddress();
  void CancelAddress();
  void OnInternalMessage(uint64_t tabId, const std::wstring& msg);
  void OpenDevTools();
  void RequestFavicon(uint64_t id);

  Tab* FindTab(uint64_t id);
  Tab* ActiveTab();
  int IndexOf(uint64_t id) const;
  std::vector<std::wstring> TabUrls() const;

  // --- chrome
  void Layout();
  void Paint();
  void DrawTabStrip(HDC dc);
  void DrawToolbar(HDC dc);
  void DrawToast(HDC dc);
  void DrawFindBar(HDC dc);
  void DrawButton(HDC dc, int which, const Rect& r, bool enabled);
  void UpdateAddressBar();
  void UpdateWindowTitle();
  void SetToast(const std::wstring& text, int ms = 4000);
  void InvalidateChrome();
  void LoadWindowState();
  void SaveWindowState(std::string* out);
  int S(int value) const { return MulDiv(value, static_cast<int>(dpi_), 96); }

  // --- commands
  void GoBack();
  void GoForward();
  void Reload();
  void GoHome();
  void FocusAddress();  void ToggleFullscreen();
  void NewTabCommand();
  void CycleTab(int delta);
  void ReopenClosedTab();
  void ToggleTabMute(uint64_t id);
  void SetAsDefaultBrowser();
  void OpenSettings();
  void AdjustZoom(double factor);
  void OpenInternalPage(const wchar_t* page);
  void ShowMainMenu();
  void ShowTabMenu();
  void CopyToClipboard(const std::wstring& text);
  int ActiveDownloads() const;
  void HandleAccelerator(int vk, bool ctrl, bool shift, bool alt, bool* handled);

  // --- game mode
  void OnGameTick();  void EnterGameMode(const f4::GameRule& rule);
  void ExitGameMode();
  void ToggleManualGameMode();
  void SampleMetrics();
  void PushStatsTo(Tab& tab);
  void PushStatsToAll();

  // --- settings / theme
  void ApplyTheme();
  void SaveConfig();
  void ApplySettingFromUi(const std::string& key, const std::string& value, uint64_t tabId);
  void PostSaved(Tab& tab, const std::string& error, int steamAdded = -1);

  // --- find in page
  void ShowFind(bool show);
  void ApplyFindQuery();
  void FindStep(int delta);
  void UpdateFindLabel();
  static LRESULT CALLBACK FindProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);

  // --- history
  void LoadHistory();
  void SaveHistory();
  void RecordHistory(Tab& tab);
  void ClearHistory();

  // --- bookmarks
  void LoadBookmarks();
  void SaveBookmarks();
  void ToggleBookmarkForActive();
  bool ActiveIsBookmarked();

  // --- privacy
  void ClearCookies();
  void ClearCache();
  void ClearCookiesForHost(const std::wstring& host);
  void ApplyForgetSites();
  void PostNotice(Tab& tab, const std::wstring& text);

  // --- updates
  void CheckForUpdates();
  void HandleUpdateResult(void* info);

  // --- extensions
  std::wstring ExtensionsDir();
  void LoadExtensions();
  void SaveExtensions();
  bool ExtensionsSupported();
  ComPtr<ICoreWebView2Profile7> ExtensionsProfile();
  void SyncExtensions();
  void InstallExtension(const std::wstring& sourceDir);
  void AddExtensionToProfile(size_t index);
  void SetExtensionEnabled(const std::string& id, bool enabled);
  void RemoveExtension(const std::string& id);
  void RefreshExtensionsPage();

  // --- downloads
  void SetDownloadState(const std::wstring& path, const char* state);

  // --- downloads
  void UpdateDownload(const std::wstring& path, COREWEBVIEW2_DOWNLOAD_STATE state,
                      int64_t received, int64_t total);
  void LoadDownloads();
  void SaveDownloads();

  // --- steam
  void ScanSteamAndAdd();

  // --- background maintenance
  void DiscardIdleTabs();
  void MaybeSaveSession();

  // --- session
  void SaveSession();
  std::vector<std::wstring> LoadSession();

  // --- selftest
  void SelftestTick();
  void FinishSelftest(bool ok, const std::wstring& detail);
  ComPtr<ICoreWebView2CookieManager> CookieManager();
  void CountCookies(ICoreWebView2CookieManager* manager, const std::wstring& uri);

  HINSTANCE hinst_ = nullptr;
  HWND hwnd_ = nullptr;
  HWND edit_ = nullptr;
  HWND findEdit_ = nullptr;
  HFONT fontUi_ = nullptr;
  HFONT fontBold_ = nullptr;
  HFONT fontSmall_ = nullptr;
  HBRUSH brushEdit_ = nullptr;
  UINT dpi_ = 96;
  Palette palette_;

  f4::Config cfg_;
  std::wstring configPath_;
  std::wstring sessionPath_;

  WebView2Api api_;
  ComPtr<ICoreWebView2Environment> env_;
  ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler* envHandler_ = nullptr;
  ICoreWebView2CreateCoreWebView2ControllerCompletedHandler* controllerHandler_ = nullptr;

  std::vector<std::shared_ptr<Tab>> tabs_;
  std::deque<uint64_t> createQueue_;
  bool creatingTab_ = false;
  uint64_t nextTabId_ = 1;
  uint64_t activeId_ = 0;
  bool envReady_ = false;

  Rect btnRect_[kBtnCount];
  Rect gameRect_;
  Rect addressRect_;
  Rect contentRect_;
  Rect toastRect_;
  Rect hudRect_;
  Rect plusRect_;
  Rect findRect_;
  Rect findCloseRect_;
  int hoverBtn_ = -1;
  bool hoverGame_ = false;
  bool hoverPlus_ = false;
  int hoverTab_ = -1;
  int hoverClose_ = -1;
  uint64_t contextTabId_ = 0;

  int dragTabIndex_ = -1;
  bool draggingTab_ = false;
  int dragStartX_ = 0;
  int dragOffsetX_ = 0;

  bool chromeHidden_ = false;
  bool toastOn_ = false;
  std::wstring toastText_;
  ULONGLONG toastUntil_ = 0;

  bool findOn_ = false;
  std::wstring findQuery_;
  int findTotal_ = 0;
  int findIndex_ = 0;

  std::vector<f4::HistoryEntry> history_;
  bool historyDirty_ = false;
  std::vector<f4::HistoryEntry> bookmarks_;
  std::vector<f4::DownloadRecord> downloads_;
  std::vector<std::pair<std::wstring, ComPtr<ICoreWebView2DownloadOperation>>> downloadOps_;
  std::wstring sessionSignature_;
  std::thread updateThread_;
  bool forgetApplied_ = false;
  std::vector<InstalledExtension> extensions_;
  bool extensionsSynced_ = false;
  bool extensionsSupportChecked_ = false;
  bool extensionsSupported_ = false;
  int tabScrollX_ = 0;
  int tabContentWidth_ = 0;
  int cookieCount_ = -1;

  f4::SystemSample metrics_;
  f4::SystemSample reportMetrics_;
  uint64_t prevCpu100ns_ = 0;
  ULONGLONG prevSampleTick_ = 0;

  f4::GameModeEngine game_{2, 3};
  bool gameActive_ = false;
  f4::GameRule gameRule_;
  ULONGLONG manualUntil_ = 0;
  uint64_t gameBaselineBytes_ = 0;
  int parkedCount_ = 0;
  std::vector<std::wstring> preGameTabs_;
  bool workspaceSwapped_ = false;

  bool selftest_ = false;
  std::wstring selftestOut_;
  int selftestPhase_ = 0;
  ULONGLONG selftestPhaseAt_ = 0;
  bool selftestOk_ = false;
  int checksTotal_ = 0;
  int checksPassed_ = 0;
  ULONGLONG createdAt_ = 0;
  int firstReadyMs_ = -1;
  int envReadyMs_ = -1;
  bool uncleanStart_ = false;
  std::vector<std::wstring> pendingRestore_;
  std::vector<std::wstring> closedTabs_;
  bool startMaximized_ = false;
  bool hasWindowState_ = false;
  RECT startRect_{};
  std::wstring lastError_;
};

}  // namespace f4w
