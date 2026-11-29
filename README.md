# For4er

<img src="assets/for4er.png" width="72" height="72" alt="For4er icon">

**A browser for people who play games.** Windows x64, v2.0.0.

For4er is not a gaming skin. There is no RGB chrome, no news feed, no store, no promo
popup, no account, no sync nag, no telemetry, and no fake "RAM limiter" dial. It is a
small native shell around Chromium whose only trick is getting out of the way when a game
starts — and showing you the megabytes it actually got out of the way.

## What it does

- **Tabs, address bar, session restore** — Chromium rendering via the WebView2 runtime
  that already ships with Windows, so the browser binary is ~0.4 MB instead of a bundled
  engine.
- **Game mode** — detects a running game by executable name, then:
  - mutes every tab so page audio cannot fight game audio,
  - parks background tabs in the low-memory tier (`MemoryUsageTargetLevel::Low`),
  - drops the browser process to below-normal priority with EcoQoS throttling,
  - denies notification permission requests and swallows desktop notifications,
  - reports how much private memory was kept out of the game when you leave.
- **Per-game workspaces** — a game can swap in its own tab set (e.g. build guides and
  patch notes) and restore your tabs when it exits.
- **Themes** — six palettes (Forge, Abyss, Toxic, Ember, Mono, Daylight), applied to the
  chrome and to the internal pages at once. No animation, no accents per-tab.
- **Live settings** — `Ctrl+,` opens a settings page that writes `for4er.ini` immediately:
  theme, search engine, every game-mode toggle.
- **Search engines** — DuckDuckGo, Google, Bing, Brave, Startpage, Yandex, Ecosia,
  Wikipedia, or your own template.
- **Extensions** — install MV3 extensions from a folder, list them with their permissions,
  enable/disable and remove. Files are copied into a managed folder; no store, no
  auto-install. No toolbar icons/popups (a WebView2 limitation).
- **Reopen closed tab** with `Ctrl+Shift+T` (last 10 tabs).
- **Mute a tab** from its context menu; a small crossed-circle marks it.
- **Window geometry** is remembered between runs, including maximized state.
- **Set as default browser** from the menu: registers the capabilities and opens the
  Windows default-apps page (Windows does not allow silent takeover).
- **Find in page** (`Ctrl+F`) with match count, next/previous and Escape to clear.
- **Bookmarks** — star button in the toolbar or `Ctrl+D`, listed at `for4er://bookmarks`.
- **History** at `for4er://history`, recorded to a human-readable `history.tsv`.
- **Downloads** at `for4er://downloads`, tracked from real download operations and kept
  across restarts.
- **Privacy controls** — clear cookies, cache or history from Settings; cookies live in the
  profile under the data folder.- **Per-site cookies** — clear one site's cookies now, or add it to "forget on start" so its
  cookies are dropped every time For4er launches.
- **Crash recovery** — after an unclean exit the next start offers to restore the previous
  session instead of silently discarding or force-restoring it.
- **Real favicons** — decoded from the engine (PNG) and shown in the tab strip; a coloured
  letter tile is used until one arrives.
- **Draggable tabs** — reorder by dragging; the order is what the session restores.
- **Download controls** — pause, resume and cancel from `for4er://downloads`.
- **Filter** history and bookmarks without leaving the page.
- **Update check** in the menu (`⋯` → Check for updates); it opens the release page when a
  newer version exists.
- **Steam library scan** — reads installed `appmanifest_*.acf` files, guesses each game's
  executable, and adds the rules in one click instead of typing exe names.
- **Idle tab parking** — background tabs idle past a configurable timeout drop into the
  low-memory tier automatically, not only while a game runs.
- **Live usage readout** — real numbers from the OS process tree in the toolbar and at
  `for4er://stats`.
- **Visible controls** — reload/home/star on the left, downloads/history/bookmarks/menu on
  the right; the downloads button shows a dot while something is downloading.
- **New tab with your top sites** — the most visited hosts, derived from local history.
  No network calls, no suggested content.
- **Tabs that scale** — the strip shrinks gracefully, then scrolls with the mouse wheel.
  Each tab carries a letter tile for its site, and the tab menu (`right click`) offers
  duplicate, copy address, close and close-others.
- **Keyboard first** — no mouse required for navigation.

## Requirements

- Windows 10/11 x64
- WebView2 Runtime (preinstalled on Windows 11; otherwise the Evergreen installer)
- To build: CMake 3.20+, and LLVM-MinGW `clang++` + `mingw32-make`
  (`winget install MartinStorsjo.LLVM-MinGW.UCRT`)

No MSVC is required — the shell is plain Win32 and the WebView2 SDK is consumed through
`WebView2Loader.dll` at runtime.

## Build

```powershell
powershell -ExecutionPolicy Bypass -File scripts\build.ps1 -Test
```

The script fetches the pinned WebView2 SDK into `vendor/webview2` on first run, handles
toolchains installed under a non-ASCII profile path, configures CMake, builds, and runs
both test suites.

Manual equivalent:

```powershell
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build -j 8
ctest --test-dir build --output-on-failure
```

## Install or run

Releases ship two ways to use For4er.

**Installer** — `For4erSetup-<version>.exe`

- per-user install to `%LOCALAPPDATA%\Programs\For4er`; no admin prompt, no UAC
- Start Menu shortcut, optional desktop shortcut, entry in Settings → Apps
- uninstall from there, or:
  ```powershell
  & "$env:LOCALAPPDATA\Programs\For4er\For4erSetup.exe" --uninstall
  ```
- settings and history survive an uninstall; add `--purge` to remove
  `%APPDATA%\For4er` and `%LOCALAPPDATA%\For4er` as well

**Portable** — `for4er-<version>-win64.zip`

- unzip anywhere and run `for4er.exe`
- the `for4er.portable` marker next to the exe makes config, session and the Chromium
  profile live in `data\` beside it, so the folder travels on a USB stick
- delete the folder to remove it; nothing is written to AppData

Both builds are unsigned by default, so SmartScreen may warn on first launch. The release
workflow signs them when a certificate is configured (`F4_SIGN_PFX_BASE64`); see
`scripts/sign.ps1`.

Run from a local build:

```powershell
.\build\for4er.exe
.\build\for4er.exe --open https://example.com
.\build\for4er.exe --paths     # shows portable vs installed storage locations
.\build\for4er.exe --version
```

Package the portable folder:

```powershell
cmake --install build --prefix dist
```

## Tests

| Suite | Command | Covers |
| --- | --- | --- |
| `core` | `build\f4tests.exe` | URL grammar, host parsing, top sites, JSON, extension manifests, game matching, game-mode hysteresis, config validation, themes, search engines, storage paths, history, bookmarks, downloads store, Steam manifest parsing, tab-parking and tab-scroll math, version comparison, release JSON, sequence moves, formatting, accounting (323 checks) |
| `browser_selftest` | `build\for4er.exe --selftest out.json` | Real Chromium: environment, tab creation, navigation, tab lifecycle, game-mode enter/exit, settings round-trip, find-in-page, history and bookmark storage, cookie add/clear, toolbar command paths, favicon decoding, extension install/remove (28 checks) |
| `setup_roundtrip` | `scripts\test-install.ps1` | Silent install into a temp dir, file layout, running `--version`, silent uninstall cleanup |
| `portable_paths` | `scripts\test-portable.ps1` | Marker file switches storage to `<exe>\data`; without it, AppData is used |

`--selftest` is the only reliable way to verify UI work without a human: it launches the
real browser engine, drives it, and writes a JSON report. Exit code `0` means every check
passed. It runs against its own config under `%LOCALAPPDATA%\For4er\selftest` so it never
touches your profile.

## Shortcuts

| Keys | Action |
| --- | --- |
| `Ctrl+T` / `Ctrl+W` | New tab / close tab |
| `Ctrl+L` | Focus address bar |
| `Ctrl+F` | Find in page (`Enter` next, `Shift+Enter` previous, `Esc` close) |
| `Ctrl+D` | Bookmark / unbookmark the current page |
| `Ctrl+Shift+T` | Reopen the last closed tab |
| `Ctrl+R`, `F5` | Reload (stops while loading) |
| `Alt+Left` / `Alt+Right` | Back / forward |
| `Ctrl+Tab` / `Ctrl+Shift+Tab` | Next / previous tab |
| `Ctrl+1` … `Ctrl+8`, `Ctrl+9` | Select tab / last tab |
| `Ctrl+,` | Settings page |
| `Ctrl++` / `Ctrl+-` / `Ctrl+0` | Zoom in / out / reset |
| `Ctrl+Shift+G` | Force game mode on/off for 30 s |
| `Ctrl+Shift+I` | DevTools |
| `F11`, `Esc` | Hide chrome / restore |
| Middle-click a tab | Close it |
| Drag a tab | Reorder it |
| Double-click empty tab strip | New tab |
| Right-click a tab | Duplicate, copy address, mute, close, close others |
| Mouse wheel over tabs | Scroll the tab strip |

## Configuration

`%APPDATA%\For4er\for4er.ini`, created on first run. Everything here is also editable from
`for4er://settings`, which writes the file for you.

```ini
[browser]
homepage=for4er://newtab
theme=forge              # forge | abyss | toxic | ember | mono | daylight
engine=duckduckgo        # duckduckgo | google | bing | brave | startpage | yandex |
                         # ecosia | wikipedia | custom
search=https://duckduckgo.com/?q=%s   # used when engine=custom
game_mode=1              # auto game detection
suspend_background=1     # park background tabs while a game runs
restore_session=1
dnd=1                    # mute + block notifications during game mode
switch_workspace=1       # apply per-game tab sets
lower_priority=1         # below-normal priority + EcoQoS while gaming
poll_ms=1500
discard_after=15         # auto-park idle background tabs after N minutes (0 = off)

[games]
cs2.exe=CS2              # exe pattern = workspace name (blank = no tab swap)
VALORANT-Win64-Shipping.exe=Valorant

[workspace:CS2]
tab=https://www.hltv.org/
tab=for4er://stats

[cookies]
forget=example.com       # cookies dropped for this host on every start
```

Extensions are managed separately under `data\extensions\` (portable) or
`%LOCALAPPDATA%\For4er\extensions\` (installed); `extensions.tsv` next to it records what is
installed. Sources are copied at install time, so moving or editing the original folder does
not break the browser.

Game patterns are case-insensitive and support `*` and `?`.

## Performance

Numbers are only allowed to come from `scripts/bench.ps1`, which runs `--selftest`
repeatedly and samples the OS process tree:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\bench.ps1 -Runs 3
```

Reference machine (Windows, WebView2 158, 3 internal tabs), measured 2026-11-29 on 2.0.0:

| Metric | Value |
| --- | --- |
| First tab ready (`readyMs`) | ~250 ms |
| Private memory, shell + engine | ~208 MB |
| Processes | 9 |
| Shell process alone (no engine) | ~20 MB |

Startup is sensitive to machine load; `--selftest` also reports `envMs` (environment
startup) so a loaded machine can be told apart from a regression. The reported memory is a
snapshot taken before the selftest's own tab churn, not the live number at exit.

Definitions: *private* is the summed committed private bytes of For4er's process tree
(the number the OS charges to the app). *Working set* is also reported by the selftest but
double-counts shared Chromium pages, so it is not used in the UI.

## Architecture

```
src/core/    pure C++20, no OS headers — URL grammar, config + settings validation,
             themes, search engines, game matching, game-mode state machine, accounting
src/win/     Win32 shell: window/chrome painting, WebView2 host, process sampling,
             power/priority, config IO, internal pages, settings, selftest
src/setup/   per-user installer/uninstaller (silent mode used by ctest)
tests/       core tests (dependency free)
scripts/     build, bench, icon generation, WebView2 SDK fetch, IID generator,
             install/portable integration tests
assets/      icon geometry output, resource definition, portable marker
vendor/      fetched WebView2 SDK (not committed)
```

One `CoreWebView2Controller` per tab, created asynchronously against a single shared
environment (one profile, one cache). Only the active controller is visible; hidden ones
are throttled by WebView2, and game mode additionally demotes them to the low-memory tier.

## Roadmap

- **2.x**: extension API coverage (storage/declarativeNetRequest/webRequest), a small curated
  catalog, extension updates; tab groups and a session manager UI.
- **Linux**: `src/core/` is already OS-independent. The shell needs a GTK/CEF port; the
  WebView2 engine does not exist on Linux, so the Windows shell cannot be reused.

## Principles

1. If a feature does not change how playing feels, it is bloat.
2. No network calls to For4er infrastructure. Ever, unless explicitly opted in.
3. No performance claim without a benchmark in `scripts/bench.ps1`.
