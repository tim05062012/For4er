## 0009 — Bookmarks, persisted downloads, cookie controls, tab scrolling

**Status:** accepted (2026-11-29)

Bookmarks reuse the history record (time + url + title) and its escaped-TSV format instead
of introducing a second storage layer. Toggle-by-URL is the whole API; the toolbar star
and `Ctrl+D` are two views of it. Duplicates are impossible by construction.

Downloads moved from a session-only vector to `downloads.tsv` with an upsert-by-path
store. The WebView2 download UI stays enabled — owning the stream would mean reimplementing
resume and error handling for no user benefit.

Cookie clearing uses `ICoreWebView2CookieManager::DeleteAllCookies` (deterministic, testable
through `CreateCookie`/`GetCookies`). Cache clearing goes through the DevTools protocol
(`Network.clearBrowserCache`) because the profile API would drag in more versioned
interfaces for one button. Per-site cookie rules are deliberately not exposed yet: WebView2
has no first-class policy surface for them, and a half-working privacy toggle is worse than
none.

Tab overflow is a clamped scroll offset rather than an overflow menu. It needs no new hit
regions, keeps every tab one click away, and `f4::ClampTabScroll` is unit tested.

Rejected: a bookmarks bar (visual noise on a minimalist chrome), a downloads manager with
cancel/pause (WebView2 already offers it in its own UI), and cookie *inspection* (the API
only enumerates per-URI, so a global "cookies" list would lie).
