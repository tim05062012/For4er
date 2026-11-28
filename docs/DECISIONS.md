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
