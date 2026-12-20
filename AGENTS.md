# AGENTS.md

For4er — a browser for gamers. v2.0.1, Windows x64. Native Win32 shell + WebView2
(Chromium) rendering. Not CEF: see `docs/DECISIONS.md` (no MSVC on the build host, and the
WebView2 runtime is already present, so the binary stays ~0.4 MB).

Versioning: feature work ships as 1.x. **2.0 is reserved for the platform step.** The
2026-11 spike (`docs/spikes/2026-11-29-engine-and-extensions.md`) found Chrome extensions
already work on WebView2, so 2.0 is now scoped as an extension manager, not an engine swap.
Never renumber a feature release to 2.0.

## Product bar (non-negotiable)

The benchmark is "better than Opera GX", and the user treats Opera GX as a failure mode.
Build the opposite of these, not a reskin of them:

- No cosmetic "gaming" features: RGB chrome, animated UI, forced themes, sound effects.
- No bloat surfaces: news feeds, promo popups, bundled storefronts, upsells.
- No forced account, no sync requirement, no telemetry collected by default.
- No RAM-limiter theater. Resource features must change real OS state and be measurable.

Gamer value must change how playing feels: per-game workspaces, parking/muting tabs while
a game runs, priority/EcoQoS demotion, notification suppression. If a feature improves none
of those, it is probably bloat. Themes must stay flat and quiet: one accent, no gradients.

## Commands

```powershell
powershell -ExecutionPolicy Bypass -File scripts\build.ps1 -Test   # fetch SDK, configure, build, ctest
powershell -ExecutionPolicy Bypass -File scripts\bench.ps1         # the only source of perf numbers
powershell -ExecutionPolicy Bypass -File scripts\package.ps1       # dist/: portable zip, setup exe, notes
.\build\f4tests.exe                                                # core unit tests
.\build\for4er.exe --selftest out.json                             # real-browser integration check
.\build\for4er.exe --open https://example.com                      # launch with a URL
powershell -ExecutionPolicy Bypass -File scripts\make-icon.ps1     # regenerate assets/for4er.ico
```

`--selftest` launches Chromium, opens tabs, verifies navigation, tab lifecycle, game-mode
enter/exit, the settings round-trip, find-in-page against a fixture page, history and
bookmark storage, a cookie add/clear round trip through the real cookie manager, opening
an internal page through the toolbar command path, the favicon PNG decoder, and an
extension install/remove round trip with a generated fixture. 28 checks; it writes JSON and
exits 0 only if all pass. `ctest` runs it as `browser_selftest`. It uses its own storage
under `%TEMP%\For4er-selftest`, so it can mutate settings safely.

`ctest` runs four suites: `core`, `browser_selftest`, `setup_roundtrip` (silent install +
uninstall into a temp dir) and `portable_paths` (marker file switches storage to
`<exe>\data`). A change is not done until all four pass.

## Toolchain gotchas

- **No MSVC.** Use LLVM-MinGW `clang++` + `mingw32-make` (`winget install
  MartinStorsjo.LLVM-MinGW.UCRT`). MSVC-only code (WRL, `__uuidof`) will not link.
- `mingw32-make` cannot launch a compiler under a non-ASCII path; `build.ps1` mirrors it
  through a junction at `C:\tools\llvm-mingw`. Keep that behaviour if you touch the script.
- CMake lists sources explicitly. Adding a `.cpp` means editing `CMakeLists.txt`.
- `src/core/` must not include `<windows.h>` or any OS header — that is what keeps it
  unit-testable and portable.
- Source files are UTF-8. Do not rewrite them with PowerShell `Set-Content`/`-replace`
  (it re-encodes and mangles non-ASCII UI strings); use the editor tools.
- GDI+ on MinGW needs `<propidl.h>` **before** `<gdiplus.h>` or `PROPID` is undefined.
  `src/win/Image.cpp` already does this; keep the order.
- Link every executable with `-static`. LLVM-MinGW otherwise imports `libc++.dll` and
  `libunwind.dll`, which do not exist on user machines (the 2.0.0 install failure). The
  `no_external_dlls` ctest inspects PE imports and fails on any compiler runtime DLL; do not
  remove the `target_link_options(... -static)` lines.
- The installer probes the WebView2 Runtime registration (`EdgeUpdate\Clients\{F3017226-…}`)
  and offers the official download link when it is missing; the app shows the same link if
  the runtime is absent.
- The icon is compiled in: `assets/for4er.rc.in` is configured into the build tree with an
  absolute path to `assets/for4er.ico`, and `src/win/Resources.h` holds `IDI_FOR4ER`.
- The installer embeds the built binary and loader as RCDATA. `setup_payload.rc` is
  generated at configure time with **numeric** ids and `#include <windows.h>`; an
  identifier name or a missing windows.h turns RCDATA into a string-typed resource that
  `FindResourceW(..., RT_RCDATA)` will never find.

## WebView2 specifics that cost hours

- **No WRL, no `__uuidof`.** Use `f4w::ComPtr` and `f4w::MakeHandler` from
  `src/win/Com.h`. Interface IIDs live in the generated `src/win/WebView2Iids.cpp`;
  regenerate with `scripts/extract-iids.ps1` after bumping the SDK.
- `ICoreWebView2EnvironmentOptions.get_TargetCompatibleBrowserVersion` must return the
  SDK's `CORE_WEBVIEW_TARGET_PRODUCT_VERSION` (`kTargetVersion` in `WebHost.cpp`).
  Returning empty fails with `E_INVALIDARG`.
- Event handlers must be `AddRef`'d by the source and released by us after `add_*`
  (`MakeHandler` + `Release`). The create-controller/create-environment callbacks are
  stored in `envHandler_`/`controllerHandler_` and released when they fire.
- Versioned interfaces are queried, never assumed: `DownloadStarting` → `_4`, `IsMuted` →
  `_8`, `MemoryUsageTargetLevel` → `_19`, `NotificationReceived` → `_24`. Degrade silently
  when absent.
- `AcceleratorKeyPressed` is a **controller** event, not a webview event; `MoveFocus` is on
  the controller too.
- A tab is not done when the controller exists: `OnControllerReady` must wire handlers and
  then call `Navigate()`. Forgetting that yields ready-but-blank tabs (this happened).
- `put_Bounds` takes physical pixels relative to the parent client area; use
  `MainWindow::Rc(contentRect_)`, never DPI-scaled logical units.
- Internal pages are `NavigateToString` HTML (`src/win/InternalPages.cpp`). They talk to the
  shell with `chrome.webview.postMessage("f4:...")`:
  `f4:search:`, `f4:goto:`, `f4:stats`, `f4:openconfig`, `f4:reload`,
  `f4:set:<key>=<value>`, `f4:find:<count>:<index>`, `f4:clearhistory`, `f4:steamscan`,
  `f4:showpath:<path>`, `f4:openpath:<path>`, `f4:bookmark:del:<url>`, `f4:clearcookies`,
  `f4:clearcache`. The host replies with `PostWebMessageAsJson` (`f4stats`, `f4saved` with
  an optional `steamAdded`, `f4notice` for one-off confirmations). Scripts run in these
  pages, so `ExecuteScript` in the selftest is the way to drive the UI headlessly.
- One shared environment, one `CoreWebView2Controller` per tab, creation serialised through
  `createQueue_`. Never create controllers concurrently.

## Themes and settings

- All chrome colors come from `palette_` (`MainWindow::ApplyTheme`), seeded by
  `f4::BuiltinThemes()`. Do not reintroduce hardcoded `COLORREF` constants in paint code.
- `f4::Config::ApplySetting` is the single validated mutation path (theme, engine, booleans,
  poll interval, homepage, search). The settings page sends `f4:set:<key>=<value>`;
  `MainWindow::ApplySettingFromUi` applies, saves, and acks. Never write `cfg_` fields from
  UI code directly.
- `f4::EffectiveSearchTemplate` is the one place that resolves engine → URL template.
- Internal pages inherit the theme through CSS variables injected by `ThemeStyle`.

## Background work

- Tabs carry `lastActiveMs`. `DiscardIdleTabs` (15 s housekeeping timer) parks tabs idle for
  `discard_after` minutes via `f4::SelectTabsToPark`. `RefreshTabVisibility` only wakes the
  active tab, so parked background tabs stay parked; game-mode exit explicitly unparks all.
- History is appended on successful navigation to `history.tsv` under the data root. It is
  plain escaped TSV (`f4::SerializeHistory`), capped at 5000 entries.
- Session snapshots are written when the tab set changes (signature compare), not only on
  close, so a crash loses at most one change.
- Downloads are tracked in memory from `DownloadStarting` + `StateChanged` and persisted to
  `downloads.tsv`; the WebView2 download UI is left enabled.
- Bookmarks live in `bookmarks.tsv` (same record shape as history, toggled by URL) and are
  surfaced by the toolbar star (`Ctrl+D`). The star redraws from the active tab's URL.
- Cookies go through `ICoreWebView2_2::get_CookieManager` → `DeleteAllCookies`. Cache
  clearing uses `Network.clearBrowserCache` over CDP. Both are wired to Settings → Privacy.
- The tab strip shrinks to a minimum width, then scrolls horizontally; `tabScrollX_` is
  clamped with `f4::ClampTabScroll` and wheel input over the strip adjusts it.
- Toolbar buttons are laid out in two clusters: `kBack..kStar` on the left, the rest on the
  right before the HUD. Command ids live in the class (`kCmdHistory` …) because the menu
  handlers and WM_COMMAND need them from another translation unit.
- Menus are native `TrackPopupMenu` calls; the tab context menu stores the target in
  `contextTabId_`. Do not add custom-painted menus.
- New-tab tiles come from `f4::TopSites`; tab icons are real favicons when the engine
  provides one, otherwise `f4::ColorForText` letter tiles.
- `Selftest` uses `reportMetrics_`, a snapshot taken before its own tab churn; the live
  `metrics_` is overwritten by the 1 s timer and would report test artifacts.
- Favicons: `ICoreWebView2_15::get_FaviconUri` + `GetFavicon(PNG)` → `f4w::DecodePngToIcon`
  (GDI+) → per-tab `HICON`, freed in `CloseTab`/`CloseAllTabs`. `--selftest` decodes an
  embedded 1×1 PNG to prove the path works without a network.
- Crash recovery: a `.running` marker in the data root is written at startup and removed on
  a clean exit. A leftover marker makes the next start open `for4er://restore` with the
  saved session in `pendingRestore_` instead of restoring silently. The selftest skips it.
- Tab drag uses mouse capture, a 6 px threshold and `f4::MoveItem`; order is what the
  session file stores.
- `closedTabs_` keeps the last 10 closed URLs (`Ctrl+Shift+T`). Tab muting is per-tab
  (`tab.muted`) and is OR-ed with game mode in `RefreshTabVisibility`.
- Window geometry is stored as `win=x,y,w,h,zoomed` in the session file; `LoadWindowState`
  runs in `CreateNativeWindow` before `Show`, which honours `startMaximized_`.
- Default-browser registration writes `HKCU\Software\For4er\Capabilities` + `For4erHTML`
  + `RegisteredApplications`, then opens `ms-settings:defaultapps`. Windows never allows a
  silent takeover; do not pretend otherwise.
- Downloads keep live `ICoreWebView2DownloadOperation`s in `downloadOps_` for
  pause/resume/cancel. Our own `"paused"`/`"cancelled"` states must not be overwritten by
  the enum in `UpdateDownload`.
- Per-site cookies: clear with `GetCookies(uri)` + `DeleteCookie`; "forget on start" sites
  live in `[cookies] forget=`. Applied once on the first controller. Hard blocking is not
  supported by WebView2 and is not pretended.
- Update check runs on a `std::thread` (WinHTTP, `--check-updates` for a CLI probe) and
  posts `kMsgUpdate` with a heap `UpdateInfo`. The menu opens the release page when newer.

## Extensions (2.0)

- Extensions are **off by default** in WebView2. `EnvOptions` implements
  `ICoreWebView2EnvironmentOptions6` and returns `AreBrowserExtensionsEnabled = TRUE`;
  without it `AddBrowserExtension` fails with `0x80070032` (`ERROR_NOT_SUPPORTED`).
- Path: `ICoreWebView2_13::get_Profile` → `ICoreWebView2Profile7` →
  `AddBrowserExtension(folder)`, `GetBrowserExtensions()`;
  `ICoreWebView2BrowserExtension` has `get_Id/get_Name/get_IsEnabled/Enable/Remove`.
- For4er copies the source folder into `<data>/extensions/<slug>-<hash>` and records it in
  `extensions.tsv`. Never reference the user's source folder: editing it uninstalls the
  extension (documented behaviour).
- `SyncExtensions` re-adds registry entries missing from the profile on the first controller.
  `ExtensionsSupported()` QIs Profile7 and hides the UI on older runtimes.
- Proven subset: MV3 content scripts and API-only extensions. **No** toolbar icon, badge or
  popup (WebView2 has no host UI), no store, no CRX install. `chrome.storage`,
  `declarativeNetRequest` and `webRequest` are unverified — see the spike doc before
  claiming Chrome compatibility.
- The selftest writes a minimal MV3 manifest, installs it, checks a non-empty id, removes it
  and checks the registry is empty again.
- Steam scanning reads `HKCU\Software\Valve\Steam\SteamPath`, `libraryfolders.vdf` and
  `appmanifest_*.acf`, then ranks executables with `f4::PickGameExecutable`. It only adds
  rules; it never edits existing ones.

## Testing rules

- Pure logic goes in `src/core/` and gets a case in `tests/test_main.cpp`. URL grammar,
  hysteresis, config parsing, settings validation, themes and search engines are cheap to
  test there.
- Anything touching the browser must be exercised in `--selftest`; a change is not done
  until `ctest` passes (both suites).
- No performance numbers in README, UI copy, or commits unless `scripts/bench.ps1`
  produced them. Private bytes (committed) are the user-facing number; working set
  double-counts shared Chromium pages and is debug-only.

## Distribution

- Two modes, one binary: installed (per-user, AppData) and portable (`for4er.portable`
  marker next to the exe → everything under `<exe>\data`). Path logic is
  `f4::ResolvePaths` in `src/core/paths.cpp`; never compute AppData paths inline.
- `For4erSetup.exe` is the installer and the uninstaller. It installs to
  `%LOCALAPPDATA%\Programs\For4er`, writes the HKCU uninstall entry and Start Menu
  shortcut. It copies itself into the install dir, so uninstall must hand off to a temp
  copy (an executable cannot delete its own directory).
- Silent flags exist for tests: `--silent --dir <path> --no-shortcuts --no-registry`,
  plus `--uninstall` and `--purge`.

## Releasing

CI (`.github/workflows/build.yml`) builds and tests every push, uploads artifacts, and on a
`v*` tag publishes the release with both assets. To release locally:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\build.ps1 -Test
powershell -ExecutionPolicy Bypass -File scripts\package.ps1
git add -A; git commit -m "..."
git tag v<ver>; git push origin main --tags
```

`package.ps1` produces `dist/for4er-<ver>-win64.zip`, `dist/For4erSetup-<ver>.exe` and
`dist/release-notes.md` (curated text from `docs/releases/v<ver>.md` plus SHA256). The
repository contains source only; binaries belong in release assets.

Signing is opt-in: `scripts/sign.ps1` signs `dist/*.exe` when `F4_SIGN_PFX` is set. CI reads
`secrets.F4_SIGN_PFX_BASE64` / `F4_SIGN_PASSWORD`, signs `build/for4er.exe`, rebuilds the
installer (it embeds the app), signs it, then packages. Without the secret the step is a
no-op; never claim a build is signed unless that step ran.

## Layout

- `src/core/` — url, config (+ `ApplySetting`, forget sites), theme, search, paths, history,
  bookmarks, downloads store, sites (top sites + colours), JSON, extension manifests, steam
  manifests, tab parking/scroll, order, update parsing, game matching + game-mode state
  machine, format, metrics
- `src/win/` — `main.cpp` entry, `MainWindow*.cpp` (chrome/tabs/web/game/settings/find/
  history/bookmarks/extensions), `WebHost`, `Image` (GDI+ favicons), `Update` (WinHTTP),
  `DefaultBrowser`, `SteamScan`, `ProcStats`, `Power`, `Store`, `InternalPages`, `Trace`,
  `Selftest`
- `src/setup/` — installer/uninstaller
- `tests/` — dependency-free core tests
- `scripts/` — build, bench, icon, SDK fetch, IID generator, install/portable tests
- Runtime data: `%APPDATA%\For4er\for4er.ini`, `%LOCALAPPDATA%\For4er\session.ini`,
  `%LOCALAPPDATA%\For4er\WebView2`, diagnostics in `%LOCALAPPDATA%\For4er\trace.log`
- Linux: not implemented. `src/core/` is portable; the Windows shell is not reusable
  because WebView2 is Windows-only.
