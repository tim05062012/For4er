# Decisions

Short records of choices that are expensive to reverse. Newest last.

## 0001 — Rendering engine: WebView2 instead of CEF

**Status:** accepted (2026-11-28)

CEF was the original plan. It cannot be built on this machine: there is no MSVC
installation, and CEF's Windows binaries are MSVC-ABI only. LLVM-MinGW cannot link
`libcef`.

WebView2 was chosen instead:

- The runtime is already installed on Windows 10/11 (158.0.4370.45 here), so the binary
  is ~0.4 MB and there is no bundled Chromium to update or ship.
- One shared Chromium installation for the whole machine; no duplicate engine per browser.
- Native Win32 shell: no Node runtime, no bundled JS framework.

Costs, accepted deliberately:

- Windows-only. Linux needs a different engine (CEF/GTK or WebKitGTK) and a new shell.
- No extension (`chrome.webstore`) support and no custom network stack.
- Tab process topology is owned by WebView2, not by us.

Revisit if a signed MSVC CI environment appears and CEF-specific control (extensions,
network interception, custom process model) becomes necessary.

## 0002 — Rejected: Electron and Tauri

**Status:** accepted (2026-11-28)

- Electron ships its own Chromium and a Node runtime; it is strictly heavier than the
  system engine and defeats the memory goal.
- Tauri also uses WebView2 but models a single application webview, not a multi-tab
  browser with per-tab controllers and process metrics. Driving the WebView2 API directly
  is less code than fighting that abstraction.

## 0003 — Windows-only for 1.0.0

**Status:** accepted (2026-11-28)

The core (`src/core/`) is OS-independent and unit tested on any platform. The shell is
Win32 + WebView2 and cannot be ported as-is. Shipping an unverified Linux shell would
violate the "no unverified claims" rule, so 1.0.0 is Windows and Linux is the next
milestone.

## 0004 — INI configuration instead of JSON

**Status:** accepted (2026-11-28)

A flat `key=value` file with sections is trivially hand-editable, needs no parser
dependency, tolerates unknown keys, and round-trips in tests. A hand-written JSON parser
would add risk for no user benefit at this size.

## 0005 — Game mode = process detection + OS scheduling, not a UI slider

**Status:** accepted (2026-11-28)

Game mode is triggered by detecting a running game executable (not the foreground window,
so alt-tabbing does not toggle anything), with a hysteresis state machine (2 hits to
enter, 3 misses to leave) to survive launcher churn.

Actions are real: mute tabs, demote background tabs to WebView2's low-memory tier, lower
the browser's priority and enable EcoQoS, deny notifications. Savings are reported from
measured private bytes, never from an estimate. A manual override exists
(`Ctrl+Shift+G`) for games that are not in the list.

## 0006 — Themes, live settings, and named search engines

**Status:** accepted (2026-11-28)

Themes are plain data (`src/core/theme.h`) so palette correctness, hex parsing and defaults
are unit tested without a window. The Win32 layer only converts `0xRRGGBB` to `COLORREF`
once, in `MainWindow::ApplyTheme`; paint code reads `palette_` and nothing else.

Settings are not a second config system: the settings page sends `f4:set:key=value`, which
funnels into `Config::ApplySetting`, the same validated mutation the file parser uses.
Invalid values are rejected with a message instead of silently persisted.

Search engines are a named table with a `custom` escape hatch. `EffectiveSearchTemplate`
is the single resolver, so the address bar, the settings page and the new-tab box cannot
disagree.

Rejected alternatives: JSON settings (parser dependency, no benefit), per-tab themes
(adds state for no gameplay value), and a separate "settings service" (the shell already
owns the config).

## 0007 — Distribution: per-user installer + portable marker

**Status:** accepted (2026-11-28)

Two modes, one binary:

- **Installed**: `For4erSetup.exe` copies the payload to `%LOCALAPPDATA%\Programs\For4er`,
  writes a HKCU uninstall entry and a Start Menu shortcut. Per-user means no UAC prompt and
  no admin rights, which matters on locked-down gaming PCs.
- **Portable**: a `for4er.portable` marker next to the exe redirects config, session and
  the Chromium profile into `<exe>\data`, so the folder can live on a USB stick.

Rejected: MSI (needs WiX/signing tooling and admin for machine-wide install), NSIS/Inno
(another external build dependency for a 1.2 MB installer), and machine-wide installs
(require elevation and break portable expectations). The installer embeds the payload as
RCDATA, so it is a single file with no side-car assets.

Uninstall keeps user data by default; `--purge` is explicit. The uninstaller hands off to
a temp copy because Windows will not let a running executable delete its own directory.

