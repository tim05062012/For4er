## 0011 — 1.1 pass: engine features we cannot fake, and ones we refuse to

**Status:** accepted (2026-11-29)

**Favicons** come from `ICoreWebView2_15::GetFavicon(PNG)`, decoded with GDI+ into one
`HICON` per tab. GDI+ was chosen over WIC because a single call decodes PNG and scales it;
WIC would need a stream, decoder, scaler and DIB copy for the same result. Icons are freed
with their tab. A coloured letter tile remains the fallback while a site has no icon.

**Crash recovery** is a marker file plus a prompt, not automatic restoration. Restoring
silently is how a crash turns into a duplicated tab set; discarding silently is how work is
lost. The marker is removed only on a clean exit.

**Per-site cookies** stop at what WebView2 actually guarantees: enumerate a URI's cookies
and delete them, plus a "forget on start" list. Blocking new cookies would require stripping
`Cookie` request headers and response `Set-Cookie` (not modifiable), which breaks logins in
ways users cannot diagnose. The UI says "clear", never "block".

**Download controls** use the operation objects (`Pause`/`Resume`/`Cancel`) and keep our own
`"paused"`/`"cancelled"` labels, because the state enum only knows in-progress/interrupted/
completed. The native WebView2 download UI stays enabled.

**Update check** queries the public releases API and opens the release page; it does not
silently download or install. Auto-install without a signature is a malware pattern.

**Code signing** is infrastructure, not a claim: `scripts/sign.ps1` and a conditional CI
step sign artifacts when a certificate secret exists. Without one, builds stay unsigned and
the docs say so.

**Tab dragging** reuses the existing strip geometry: capture, 6 px threshold, `MoveItem`,
and the session order is the visible order. No ghost image library, no animation.

## 0012 — Extensions stay on WebView2; 2.0 is a manager, not an engine switch

**Status:** accepted (2026-11-29), spike `docs/spikes/2026-11-29-engine-and-extensions.md`

The 2.0 plan assumed Chrome extensions required CEF or a Chromium fork. The spike disproved
that: WebView2 exposes `ICoreWebView2Profile7::{AddBrowserExtension, GetBrowserExtensions}`
and runs MV3 content scripts once `AreBrowserExtensionsEnabled` is set on
`ICoreWebView2EnvironmentOptions6` before environment creation. Verified on runtime
158.0.4370.45 with a local page and a real content script (`hr=0`, title changed).

Consequences:

- No engine change. CEF would cost weeks (MSVC toolchain, CEF build, shell rewrite) and
  still lacks extension *UI* surfaces, exactly like WebView2.
- 2.0 = extension manager: install from a folder/zip into a managed directory, list,
  enable/disable, remove, show manifest permissions, curated catalog. Extensions are
  copied, not referenced in place, because editing a referenced folder uninstalls them.
- The feature must be feature-detected (`ICoreWebView2Profile7` + runtime version) and fail
  closed on older runtimes.
- A follow-up spike must confirm the APIs real extensions need (`chrome.storage`,
  `declarativeNetRequest`, `webRequest`) before release notes can claim Chrome extension
  compatibility. Content scripts alone are proven.

Rejected: Chromium fork (months of infrastructure for a 0.4 MB shell), CEF migration (same
limitations, more build pain), and pretending "extensions unsupported" was permanent.

## 0013 — 2.0 ships the extension manager and the remaining platform basics

**Status:** accepted (2026-11-29)

Built on ADR 0012:

- Extensions: `AreBrowserExtensionsEnabled` on environment options, managed copies under
  `data/extensions`, registry in `extensions.tsv`, UI at `for4er://extensions` with install
  from folder, enable/disable, remove and manifest permission summaries. Features are
  feature-detected; older runtimes simply hide the section. No store, no auto-install, no
  toolbar UI (platform limitation).
- `Ctrl+Shift+T` reopens from a 10-entry closed-tab stack.
- Per-tab mute is independent from game-mode mute; both are OR-ed at the only place that
  calls `put_IsMuted`.
- Window geometry (including maximized) is persisted as one extra line in the session file.
  Rejected: a separate settings file for one line.
- Default-browser registration writes the HKCU capabilities and opens the Windows
  default-apps page. Silent takeover is impossible on Windows 10/11, so the UI says "pick
  For4er in the page that just opened" instead of claiming success.

Rejected for this release: a curated extension catalog (needs the API-coverage spike
first), CRX unpacking (needs a zip/CRX parser), and multi-window (a separate project).

## 0014 — Static C++ runtime; the installer checks WebView2

**Status:** accepted (2026-11-29)

A clean machine could not start For4er 2.0.0: PE imports included `libc++.dll` and
`libunwind.dll` from the LLVM-MinGW toolchain. Every executable now links with `-static`,
so the only non-system dependencies are the UCRT API sets (part of Windows 10+) and
`WebView2Loader.dll` (shipped next to the exe / embedded in the setup).

A CI test (`scripts/check-imports.ps1`, ctest `no_external_dlls`) inspects PE imports and
fails on libc++/libunwind/libgcc/libstdc++/libwinpthread/vcruntime. The installer probes the
WebView2 Runtime registration and offers the official download when it is missing; the app
shows the same link if the runtime is absent.

Rejected: shipping the MinGW runtime DLLs next to the exe (more files, version skew, and the
installer embeds only two payloads).


