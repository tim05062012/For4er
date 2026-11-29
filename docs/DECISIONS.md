## 0011 — 2.0 pass: engine features we cannot fake, and ones we refuse to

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
