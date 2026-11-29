## 0008 — Daily-driver features: find, history, downloads, Steam scan, auto-park

**Status:** accepted (2026-11-29)

**Find in page** has no WebView2 API, so it is implemented as an injected script that wraps
matches in `<mark>` elements and reports counts over the existing message channel. The
script is idempotent and re-injected on every query, which keeps it working after
navigation without tracking document lifecycles.

**History** is escaped TSV (`time\turl\ttitle`), not a database. It is human-inspectable,
survives corruption line-by-line, and the cap (5000) makes a full rewrite cheap. Entries
are recorded on navigation completion, not on start, so failed loads do not pollute it.

**Downloads** are tracked from `DownloadStarting` plus `StateChanged`. The WebView2 download
UI stays enabled: replacing it would mean owning stream handling, and a broken download
path is worse than a duplicated list. The list is session-scoped by design.

**Steam scan** reads `libraryfolders.vdf` and `appmanifest_*.acf`, then ranks candidate
executables by name tokens, initials (`cs2` for Counter-Strike 2), root placement, and a
deny-list of installers/anti-cheat helpers. It only suggests additions; it never rewrites
existing rules, because a wrong `exe` pattern silently disables game mode for that game.

**Idle tab parking** uses `MemoryUsageTargetLevel::Low` after `discard_after` minutes. It is
a hint, not a kill: WebView2 decides whether to reclaim. `RefreshTabVisibility` only wakes
the active tab, otherwise the sweep would be undone on every click; game-mode exit unparks
everything explicitly.

**CI**: GitHub Actions downloads a pinned LLVM-MinGW release, runs all four suites, uploads
artifacts, and publishes releases from tags. The workflow is the release path; local
`package.ps1` exists so the same artifacts can be produced offline.
