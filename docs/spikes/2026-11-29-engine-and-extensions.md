# Spike: engine choice and Chrome extensions

Date: 2026-11-29
Question: what would it take to support Chrome extensions, and is 2.0 really an engine switch?

## TL;DR

- **Extensions already work on WebView2**, via `ICoreWebView2Profile7`, provided the environment
  option `AreBrowserExtensionsEnabled` is `TRUE` **before** environment creation.
- Verified on this machine: a manifest-v3 extension installed with `hr=0` and its content
  script changed `document.title` of a local page to `F4EXT-OK`.
- Without the flag, `AddBrowserExtension` returns `0x80070032` (`ERROR_NOT_SUPPORTED`) —
  exactly what Microsoft documents.
- Therefore **CEF is not required for extensions**. 2.0 should be an extension manager, not
  an engine rewrite.

## What was actually tested

- OS: Windows 11, WebView2 runtime 158.0.4370.45, SDK 1.0.4370.26.
- Local HTTP server on 127.0.0.1:8099, a one-page site.
- Unpacked MV3 extension:
  ```json
  { "manifest_version": 3, "name": "For4er Spike", "version": "1.0",
    "content_scripts": [{ "matches": ["http://127.0.0.1/*"], "js": ["content.js"] }] }
  ```
  `content.js`: `document.title = "F4EXT-OK";`
- Path: `ICoreWebView2_13::get_Profile` -> `ICoreWebView2Profile7::AddBrowserExtension(dir)`.
- Result: `AddBrowserExtension hr=0`, callback `hr=0`, `name=For4er Spike`, window title
  `F4EXT-OK - For4er`.

## API notes

- The flag is on `ICoreWebView2EnvironmentOptions6::put_AreBrowserExtensionsEnabled`.
  Our `EnvOptions` must implement that interface as well as the base and QI it; otherwise
  WebView2 reads the default (`FALSE`) and the install fails.
- `ICoreWebView2BrowserExtension` exposes `get_Name`, `get_IsEnabled`, `Enable(BOOL)` and
  `Remove`. `GetBrowserExtensions` returns the installed set.
- Adding the same folder again reinstalls; **editing the folder removes the extension**
  (documented behaviour) — the manager must copy the extension into a stable per-profile
  folder instead of referencing the user's source folder.
- Extension UI entry points (toolbar icon, badge, popup, options page) have **no host UI in
  WebView2**. Content scripts, background service workers and API-only extensions are the
  realistic subset.

## Options and cost

| Option | Effort | Gets us | Costs |
| --- | --- | --- | --- |
| WebView2 extension API | days–weeks | MV3 unpacked extensions, manager UI | no store, no toolbar UI, runtime version dependence |
| CEF Chrome runtime | weeks | same extension engine, more host control | MSVC toolchain, CEF build, shell rewrite, lose Edge runtime servicing |
| Chromium fork | months | full Chrome semantics, store, UI surfaces | 100 GB checkout, hours per build, own updater/signing/branding |
| No extensions | zero | nothing | loses the main "real browser" argument |

This machine (24 cores, 63 GB RAM, 1.1 TB free, no MSVC/SDK) *could* build Chromium after
installing the toolchain, but that is a product decision, not a spike.

## Recommendation

1. **Do not change the engine.** WebView2 already runs extensions.
2. Make **2.0 = extension manager**: install from folder/zip (copied into a managed
   directory), list, enable/disable, remove, show manifest permissions, and a small
   curated catalog shipped with the app (no store scraping, no auto-install from the web).
3. Feature-detect: QI for `ICoreWebView2Profile7` and require runtime >= the version that
   introduced it; hide the section when absent.
4. Run a **second spike** with real extensions before promising "Chrome extensions work":
   unverified APIs include `chrome.storage`, `declarativeNetRequest`, `webRequest`, and
   whether a real blocker (uBlock Origin Lite) behaves.

## Risks

- The extension host is relatively young; behaviour may change between runtime versions.
  Pin the SDK, test against the minimum supported runtime, fail closed.
- Extensions get full access to pages. Installation must be explicit, show the permissions
  from `manifest.json`, and never auto-install.
- MV2 is dead in Chrome; plan for MV3 only.

## Decision

See ADR 0012 in `docs/DECISIONS.md`: no engine change; 2.0 is the extension manager, with a
follow-up API-coverage spike before any release notes claim "Chrome extensions supported".
