## 0010 — Interface pass: visible buttons, letter tiles, top sites

**Status:** accepted (2026-11-29)

The user asked for more UI without losing the minimalist stance. The split:

- **Buttons for destinations, menu for the rest.** Downloads, history and bookmarks are
  one-click buttons because they are frequent; settings/about/game-mode/zoom/exit live in
  a `⋯` menu so the toolbar stays one row.
- **Letter tiles instead of favicons.** Real favicons require decoding arbitrary ICO/PNG
  (and SVG, which WIC cannot read), plus per-tab caching and async plumbing. Coloured
  initials from the host are deterministic, testable (`f4::ColorForText`), and match the
  flat chrome. Favicons remain a possible opt-in later; they are not on the critical path.
- **Top sites on the new tab** are computed from local history (`f4::TopSites`), not
  fetched from a service. With no history the page shows the four internal destinations.
- **Native menus.** A custom-painted menu would need hover tracking, keyboard navigation
  and theming; the system menu already does all of that. It may look light on a dark
  chrome, which is an acceptable trade for correctness.
- **Loading state** is a recoloured toolbar border, not an animation, per the product
  rules.

Rejected: a bookmarks bar (noise), a downloads shelf with progress bars (the page and the
toolbar dot are enough), and per-tab favicon downloads (network per tab, against the
"no calls we do not need" rule).
