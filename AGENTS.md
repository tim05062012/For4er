# AGENTS.md

For4er — a browser for gamers. v1.0.1, Windows x64. Native Win32 shell + WebView2
(Chromium) rendering. Not CEF: see `docs/DECISIONS.md` (no MSVC on the build host, and the
WebView2 runtime is already present, so the binary stays ~0.4 MB).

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
.\build\f4tests.exe                                                # core unit tests
.\build\for4er.exe --selftest out.json                             # real-browser integration check
powershell -ExecutionPolicy Bypass -File scripts\make-icon.ps1     # regenerate assets/for4er.ico
```

`--selftest` launches Chromium, opens tabs, verifies navigation, tab lifecycle, game-mode
enter/exit, and the settings round-trip (JS → host → config file → palette). 16 checks; it
writes JSON and exits 0 only if all pass. `ctest` runs it as `browser_selftest`. It uses its
own config under `%LOCALAPPDATA%\For4er\selftest`, so it can mutate settings safely.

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
- The icon is compiled in: `assets/for4er.rc.in` is configured into the build tree with an
  absolute path to `assets/for4er.ico`, and `src/win/Resources.h` holds `IDI_FOR4ER`.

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
  `f4:set:<key>=<value>`. The host replies with `PostWebMessageAsJson` (`f4stats`,
  `f4saved`). Scripts run in these pages, so `ExecuteScript` in the selftest is the way to
  drive the UI headlessly.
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

## Testing rules

- Pure logic goes in `src/core/` and gets a case in `tests/test_main.cpp`. URL grammar,
  hysteresis, config parsing, settings validation, themes and search engines are cheap to
  test there.
- Anything touching the browser must be exercised in `--selftest`; a change is not done
  until `ctest` passes (both suites).
- No performance numbers in README, UI copy, or commits unless `scripts/bench.ps1`
  produced them. Private bytes (committed) are the user-facing number; working set
  double-counts shared Chromium pages and is debug-only.

## Releasing

```powershell
powershell -ExecutionPolicy Bypass -File scripts\build.ps1 -Test
cmake --install build --prefix dist
Compress-Archive dist\for4er.exe,dist\WebView2Loader.dll,dist\README.md dist\for4er-<ver>-win64.zip -Force
git add -A; git commit -m "..."
git tag v<ver>; git push origin main --tags
gh release create v<ver> dist\for4er-<ver>-win64.zip --title "For4er <ver>" --notes-file dist\release-notes.md
```

The repository contains source only: `build/`, `dist/`, `vendor/webview2/` and
`bench/results.json` are ignored. Binaries belong in release assets.

## Layout

- `src/core/` — url, config (+ `ApplySetting`), theme, search, game matching + game-mode
  state machine, format, metrics
- `src/win/` — `main.cpp` entry, `MainWindow*.cpp` (chrome/tabs/web/game/settings),
  `WebHost` (loader + env options), `ProcStats`, `Power`, `Store`, `InternalPages`,
  `Trace`, `Selftest`
- `tests/` — dependency-free core tests
- `scripts/` — build, bench, icon, SDK fetch, IID generator
- Runtime data: `%APPDATA%\For4er\for4er.ini`, `%LOCALAPPDATA%\For4er\session.ini`,
  `%LOCALAPPDATA%\For4er\WebView2`, diagnostics in `%LOCALAPPDATA%\For4er\trace.log`
- Linux: not implemented. `src/core/` is portable; the Windows shell is not reusable
  because WebView2 is Windows-only.
