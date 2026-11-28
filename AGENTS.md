# AGENTS.md

For4er — a browser for gamers. v1.0.0, Windows x64. Native Win32 shell + WebView2
(Chromium) rendering. Not CEF: see `docs/DECISIONS.md` (no MSVC on the build host, and
the WebView2 runtime is already present, so the binary stays ~0.4 MB).

## Product bar (non-negotiable)

The benchmark is "better than Opera GX", and the user treats Opera GX as a failure mode.
Build the opposite of these, not a reskin of them:

- No cosmetic "gaming" features: RGB chrome, animated UI, forced themes, sound effects.
- No bloat surfaces: news feeds, promo popups, bundled storefronts, upsells.
- No forced account, no sync requirement, no telemetry collected by default.
- No RAM-limiter theater. Resource features must change real OS state and be measurable.

Gamer value must change how playing feels: per-game workspaces, parking/muting tabs while
a game runs, priority/EcoQoS demotion, notification suppression. If a feature improves none
of those, it is probably bloat.

## Commands

```powershell
powershell -ExecutionPolicy Bypass -File scripts\build.ps1 -Test   # fetch SDK, configure, build, ctest
powershell -ExecutionPolicy Bypass -File scripts\bench.ps1         # the only source of perf numbers
.\build\f4tests.exe                                                # core unit tests
.\build\for4er.exe --selftest out.json                             # real-browser integration check
```

`--selftest` launches Chromium, opens tabs, verifies navigation and game-mode enter/exit
(11 checks), writes JSON, exits 0 only if all pass. It is the only way to verify UI work
without a human. `ctest` runs it as `browser_selftest`.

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
- Internal pages are `NavigateToString` HTML (`src/win/InternalPages.cpp`) and talk to the
  shell with `chrome.webview.postMessage("f4:...")` (`f4:search:`, `f4:goto:`, `f4:stats`,
  `f4:openconfig`, `f4:reload`). Host replies with `PostWebMessageAsJson`.
- One shared environment, one `CoreWebView2Controller` per tab, creation serialised through
  `createQueue_`. Never create controllers concurrently.

## Testing rules

- Pure logic goes in `src/core/` and gets a case in `tests/test_main.cpp`. Hysteresis,
  URL grammar and config parsing regressions are cheap to test there.
- Anything touching the browser must be exercised in `--selftest`; a change is not done
  until `ctest` passes (both suites).
- No performance numbers in README, UI copy, or commits unless `scripts/bench.ps1`
  produced them. Private bytes (committed) are the user-facing number; working set
  double-counts shared Chromium pages and is debug-only.

## Layout

- `src/core/` — url, config (INI), game matching + game-mode state machine, format, metrics
- `src/win/` — `main.cpp` entry, `MainWindow*.cpp` (chrome/tabs/web/game), `WebHost`
  (loader + env options), `ProcStats`, `Power`, `Store`, `InternalPages`, `Selftest`
- `tests/` — dependency-free core tests
- `scripts/` — build, bench, SDK fetch, IID generator
- Runtime data: `%APPDATA%\For4er\for4er.ini`, `%LOCALAPPDATA%\For4er\session.ini`,
  `%LOCALAPPDATA%\For4er\WebView2`, diagnostics in `%LOCALAPPDATA%\For4er\trace.log`
- Linux: not implemented. `src/core/` is portable; the Windows shell is not reusable
  because WebView2 is Windows-only.
