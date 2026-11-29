#include "win/InternalPages.h"

#include <string>

#include <cctype>
#include <cwctype>

#include "core/format.h"
#include "core/search.h"
#include "core/sites.h"
#include "core/theme.h"
#include "core/url.h"
#include "win/Text.h"

namespace f4w {
namespace {

const wchar_t* kCss = LR"CSS(
:root{
  --bg:#0f1115; --card:#161a22; --line:#242a36; --text:#e7e9f0;
  --dim:#8b93a7; --accent:#7c5cff; --field:#0b0d12; --danger:#ff5c7a; --ok:#37d67a;
}
*{box-sizing:border-box}
html,body{margin:0;height:100%}
body{
  background:var(--bg); color:var(--text);
  font:15px/1.5 "Segoe UI",system-ui,sans-serif;
  display:flex; align-items:center; justify-content:center;
  -webkit-font-smoothing:antialiased;
}
.wrap{width:min(820px,92vw);padding:32px 0}
h1{font-size:15px;font-weight:600;letter-spacing:.08em;text-transform:uppercase;color:var(--dim);margin:0 0 18px}
h2{font-size:13px;font-weight:600;color:var(--dim);text-transform:uppercase;letter-spacing:.06em;margin:22px 0 10px}
a{color:var(--accent);text-decoration:none}
a:hover{text-decoration:underline}
.card{background:var(--card);border:1px solid var(--line);border-radius:12px;padding:8px 18px}
.row{display:flex;justify-content:space-between;align-items:center;gap:18px;padding:10px 0;border-bottom:1px solid var(--line);font-size:14px}
.row:last-child{border-bottom:0}
.k{color:var(--dim)}
.v{font-variant-numeric:tabular-nums;text-align:right}
.small{font-size:12px}
.dim{color:var(--dim)}
.hit{display:block;padding:8px 0;border-bottom:1px solid var(--line);font-size:14px}
.hit:last-child{border-bottom:0}
.hit-url{display:block;color:var(--dim);font-size:12px;word-break:break-all}
.hit-time{float:right;color:var(--dim);font-size:12px;padding-left:12px}
input[type=text],input[type=number],input:not([type]){
  background:var(--field);border:1px solid var(--line);border-radius:10px;
  color:var(--text);font:inherit;padding:12px 14px;outline:none
}
input[type=number]{padding:7px 10px}
input:focus,select:focus{border-color:var(--accent)}
select{
  background:var(--field);border:1px solid var(--line);border-radius:8px;color:var(--text);
  font:inherit;font-size:13px;padding:7px 10px;outline:none;min-width:170px
}
input[type=checkbox]{width:18px;height:18px;accent-color:var(--accent);cursor:pointer}
label.row{cursor:pointer}
button{
  background:transparent;border:1px solid var(--line);border-radius:8px;color:var(--text);
  font:inherit;font-size:13px;padding:8px 14px;cursor:pointer
}
button:hover{border-color:var(--accent);color:#fff}
.muted{color:var(--dim);font-size:13px;margin-top:14px}
.status{min-height:20px;margin-top:12px;font-size:13px}
.empty{color:var(--dim);font-size:14px;padding:18px 0;text-align:center}
.tiles{display:grid;grid-template-columns:repeat(4,1fr);gap:12px;margin-top:20px}
.tile{
  display:flex;flex-direction:column;gap:7px;min-width:0;
  background:var(--card);border:1px solid var(--line);border-radius:12px;
  padding:14px;text-decoration:none;color:var(--text)
}
.tile:hover{border-color:var(--accent)}
.tile-icon{
  width:32px;height:32px;border-radius:9px;display:flex;align-items:center;
  justify-content:center;font-weight:600;color:#fff;font-size:15px
}
.tile-host{font-size:13px;font-weight:600;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.tile-title{font-size:12px;color:var(--dim);overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
)CSS";

std::wstring EscapeHtml(const std::wstring& in) {
  std::wstring out;
  out.reserve(in.size());
  for (wchar_t c : in) {
    switch (c) {
      case L'&': out += L"&amp;"; break;
      case L'<': out += L"&lt;"; break;
      case L'>': out += L"&gt;"; break;
      case L'"': out += L"&quot;"; break;
      default: out += c;
    }
  }
  return out;
}

std::wstring Page(const std::wstring& title, const std::wstring& body, const std::wstring& script = L"") {
  return L"<!doctype html><html><head><meta charset=\"utf-8\"><title>" + EscapeHtml(title) +
         L"</title><style>" + kCss + L"</style></head><body><div class=\"wrap\">" + body +
         L"</div><script>" + script + L"</script></body></html>";
}

std::wstring Checked(bool value) { return value ? L" checked" : L""; }

// Internal pages follow the chrome theme: same tokens, injected as CSS variables.
std::wstring ThemeStyle(const f4::Config& cfg) {
  const f4::Theme* found = f4::FindTheme(cfg.theme);
  const f4::Theme& t = found ? *found : f4::DefaultTheme();
  auto hex = [](uint32_t rgb) { return L"#" + Utf8ToWide(f4::ToHexColor(rgb)); };
  return L"<style>:root{--bg:" + hex(t.bg) + L";--card:" + hex(t.chrome) + L";--line:" +
         hex(t.line) + L";--text:" + hex(t.text) + L";--dim:" + hex(t.dim) + L";--accent:" +
         hex(t.accent) + L";--field:" + hex(t.field) + L";--danger:" + hex(t.danger) +
         L";}</style>";
}

std::wstring Nav() {
  return L"<p class=\"muted\"><a href=\"#\" data-url=\"for4er://bookmarks\">Bookmarks</a> &middot; "
         L"<a href=\"#\" data-url=\"for4er://history\">History</a> &middot; "
         L"<a href=\"#\" data-url=\"for4er://downloads\">Downloads</a> &middot; "
         L"<a href=\"#\" data-url=\"for4er://extensions\">Extensions</a> &middot; "
         L"<a href=\"#\" data-url=\"for4er://settings\">Settings</a> &middot; "
         L"<a href=\"#\" data-url=\"for4er://stats\">Usage</a></p>";
}

const wchar_t* kNavScript = LR"JS(
function post(m){ chrome.webview.postMessage(m); }
document.addEventListener('click', e => {
  const a = e.target.closest('[data-url]');
  if (!a) return;
  e.preventDefault();
  post('f4:goto:' + a.dataset.url);
});
)JS";

std::wstring NewTab(const f4::Config& cfg, const std::vector<f4::HistoryEntry>& history) {
  std::wstring body = ThemeStyle(cfg) + LR"HTML(
<h1>For4er</h1>
<input id="q" placeholder="Search or enter address" autofocus
       autocomplete="off" spellcheck="false">
<div class="tiles">
)HTML";

  const auto sites = f4::TopSites(history, 8);
  if (sites.empty()) {
    struct StaticTile {
      const wchar_t* label;
      const wchar_t* url;
      const wchar_t* letter;
    };
    const StaticTile tiles[] = {
        {L"History", L"for4er://history", L"H"},
        {L"Bookmarks", L"for4er://bookmarks", L"B"},
        {L"Downloads", L"for4er://downloads", L"D"},
        {L"Settings", L"for4er://settings", L"S"},
    };
    for (const StaticTile& tile : tiles) {
      const uint32_t color = f4::ColorForText(WideToUtf8(tile.label));
      body += L"<a class=\"tile\" href=\"#\" data-url=\"" + std::wstring(tile.url) + L"\">" +
              L"<span class=\"tile-icon\" style=\"background:#" +
              Utf8ToWide(f4::ToHexColor(color)) + L"\">" + tile.letter + L"</span>" +
              L"<span class=\"tile-host\">" + tile.label + L"</span>" +
              L"<span class=\"tile-title\">Open</span></a>";
    }
  } else {
    for (const f4::TopSite& site : sites) {
      const std::wstring host = Utf8ToWide(site.host);
      const uint32_t color = f4::ColorForText(site.host);
      wchar_t initial = L'?';
      for (wchar_t c : host) {
        if (std::isalnum(static_cast<unsigned char>(c))) {
          initial = static_cast<wchar_t>(std::towupper(c));
          break;
        }
      }
      body += L"<a class=\"tile\" href=\"#\" data-url=\"" + EscapeHtml(Utf8ToWide(site.url)) +
              L"\"><span class=\"tile-icon\" style=\"background:#" +
              Utf8ToWide(f4::ToHexColor(color)) + L"\">" + std::wstring(1, initial) + L"</span>" +
              L"<span class=\"tile-host\">" + EscapeHtml(host) + L"</span>" +
              L"<span class=\"tile-title\">" +
              EscapeHtml(site.title.empty() ? host : Utf8ToWide(site.title)) + L"</span></a>";
    }
  }

  body += L"</div><div class=\"muted\">Ctrl+T new tab &middot; Ctrl+L address &middot; "
          L"Ctrl+F find &middot; Ctrl+D bookmark &middot; Ctrl+Shift+G game mode</div>";
  body += Nav();

  std::wstring script = std::wstring(kNavScript) + LR"JS(
const q = document.getElementById('q');
q.addEventListener('keydown', e => {
  if (e.key === 'Enter' && q.value.trim()) post('f4:search:' + q.value);
});
)JS";
  return Page(L"New tab", body, script);
}

std::wstring History(const f4::Config& cfg, const std::vector<f4::HistoryEntry>& entries) {
  std::wstring body = ThemeStyle(cfg) + L"<h1>History</h1>";

  if (entries.empty()) {
    body += L"<div class=\"card\"><div class=\"empty\">Nothing yet. Pages you visit show up here.</div></div>";
  } else {
    body += L"<input id=\"filter\" placeholder=\"Filter history\" style=\"margin-bottom:10px\">";
    body += L"<div class=\"card\">";
    size_t shown = 0;
    for (const f4::HistoryEntry& e : entries) {
      if (shown++ >= 200) break;
      const std::wstring url = Utf8ToWide(e.url);
      const std::wstring title = e.title.empty() ? url : Utf8ToWide(e.title);
      body += L"<a href=\"#\" class=\"hit\" data-url=\"" + EscapeHtml(url) + L"\">" +
              EscapeHtml(title) + L"<span class=\"hit-url\">" + EscapeHtml(url) + L"</span></a>";
    }
    body += L"</div>";
    body += L"<p><button id=\"clear\">Clear history</button></p>";
  }
  body += Nav();

  std::wstring script = std::wstring(kNavScript) + LR"JS(
const clear = document.getElementById('clear');
if (clear) clear.addEventListener('click', () => post('f4:clearhistory'));
const filter = document.getElementById('filter');
if (filter) filter.addEventListener('input', () => {
  const q = filter.value.toLowerCase();
  for (const hit of document.querySelectorAll('.hit'))
    hit.style.display = hit.textContent.toLowerCase().includes(q) ? '' : 'none';
});
)JS";
  return Page(L"History", body, script);
}

std::wstring ExtensionPage(const f4::Config& cfg, const PageContext& ctx) {
  std::wstring body = ThemeStyle(cfg) + L"<h1>Extensions</h1>";

  if (!ctx.extensionsSupported) {
    body += L"<div class=\"card\"><div class=\"empty\">This WebView2 runtime does not "
            L"support browser extensions. Update Microsoft Edge WebView2 and try again.</div></div>";
  } else {
    body += L"<div class=\"card\"><div class=\"row\"><span class=\"k\">Install from folder"
            L"</span><span><input id=\"path\" placeholder=\"C:\\ext\\my-extension\" "
            L"style=\"width:300px;padding:8px 10px\"> "
            L"<button id=\"add\">Install</button></span></div></div>";

    if (!ctx.extensions || ctx.extensions->empty()) {
      body += L"<div class=\"card\"><div class=\"empty\">No extensions installed.</div></div>";
    } else {
      body += L"<div class=\"card\">";
      for (const InstalledExtension& ext : *ctx.extensions) {
        const std::wstring name = EscapeHtml(Utf8ToWide(ext.name));
        const std::wstring version = EscapeHtml(Utf8ToWide(ext.version));
        const std::wstring permissions = EscapeHtml(Utf8ToWide(ext.permissions));
        const std::wstring id = EscapeHtml(Utf8ToWide(ext.id));

        body += L"<div class=\"row\"><span class=\"k\">" + name +
                L" <span class=\"small dim\">v" + version + L"</span></span><span>";
        if (!ext.id.empty()) {
          if (ext.enabled) body += L"<button data-act=\"disable\" data-id=\"" + id +
                                     L"\" style=\"padding:4px 10px;font-size:12px\">Disable</button> ";
          else body += L"<button data-act=\"enable\" data-id=\"" + id +
                        L"\" style=\"padding:4px 10px;font-size:12px\">Enable</button> ";
          body += L"<button data-act=\"remove\" data-id=\"" + id +
                  L"\" style=\"padding:4px 10px;font-size:12px\">Remove</button>";
        } else {
          body += L"<span class=\"dim small\">not loaded</span>";
        }
        body += L"</span></div>";
        body += L"<div class=\"row\"><span class=\"v small dim\" style=\"word-break:break-all\">" +
                permissions + L"</span></div>";
      }
      body += L"</div>";
    }
  }

  body += L"<div class=\"muted\">Extensions run inside the page and can read or change the "
          L"sites you visit. For4er installs from a folder into its own managed copy; there is "
          L"no store and nothing is installed automatically.</div>";
  body += Nav();

  std::wstring script = std::wstring(kNavScript) + LR"JS(
const add = document.getElementById('add');
if (add) add.addEventListener('click', () => {
  const path = document.getElementById('path').value.trim();
  if (path) post('f4:ext:add:' + path);
});
for (const b of document.querySelectorAll('[data-act]'))
  b.addEventListener('click', () => post('f4:ext:' + b.dataset.act + ':' + b.dataset.id));
)JS";
  return Page(L"Extensions", body, script);
}

std::wstring Restore(const f4::Config& cfg, int count) {
  std::wstring body = ThemeStyle(cfg) + L"<h1>Restore tabs</h1>";
  body += L"<div class=\"card\"><p style=\"margin:0 0 8px\">For4er did not close cleanly last time.</p>";
  body += L"<p style=\"margin:0\" class=\"dim\">" + std::to_wstring(count) +
          L" tab(s) from the previous session are available.</p></div>";
  body += L"<p><button id=\"restore\">Restore tabs</button> "
          L"<button id=\"discard\">Start fresh</button></p>";
  body += L"<div class=\"muted\">Starting fresh clears the saved session. History and "
          L"bookmarks are kept.</div>";

  std::wstring script = LR"JS(
function post(m){ chrome.webview.postMessage(m); }
document.getElementById('restore').addEventListener('click', () => post('f4:restore'));
document.getElementById('discard').addEventListener('click', () => post('f4:discard'));
)JS";
  return Page(L"Restore tabs", body, script);
}

std::wstring Bookmarks(const f4::Config& cfg, const std::vector<f4::HistoryEntry>& entries) {
  std::wstring body = ThemeStyle(cfg) + L"<h1>Bookmarks</h1>";
  if (entries.empty()) {
    body += L"<div class=\"card\"><div class=\"empty\">No bookmarks yet. Press Ctrl+D on a page.</div></div>";
  } else {
    body += L"<input id=\"filter\" placeholder=\"Filter bookmarks\" style=\"margin-bottom:10px\">";
    body += L"<div class=\"card\">";
    for (const f4::HistoryEntry& e : entries) {
      const std::wstring url = Utf8ToWide(e.url);
      const std::wstring title = e.title.empty() ? url : Utf8ToWide(e.title);
      body += L"<div class=\"hit\">";
      body += L"<button data-act=\"unbookmark\" data-target=\"" + EscapeHtml(url) +
              L"\" style=\"float:right;padding:4px 10px;font-size:12px\">Remove</button>";
      body += L"<a href=\"#\" data-url=\"" + EscapeHtml(url) + L"\">" + EscapeHtml(title) +
              L"</a><span class=\"hit-url\">" + EscapeHtml(url) + L"</span></div>";
    }
    body += L"</div>";
  }
  body += Nav();

  std::wstring script = std::wstring(kNavScript) + LR"JS(
document.addEventListener('click', e => {
  const b = e.target.closest('[data-act="unbookmark"]');
  if (!b) return;
  e.preventDefault();
  post('f4:bookmark:del:' + b.dataset.target);
});
const filter = document.getElementById('filter');
if (filter) filter.addEventListener('input', () => {
  const q = filter.value.toLowerCase();
  for (const hit of document.querySelectorAll('.hit'))
    hit.style.display = hit.textContent.toLowerCase().includes(q) ? '' : 'none';
});
)JS";
  return Page(L"Bookmarks", body, script);
}

std::wstring FormatDownloadSize(const DownloadView& d) {  std::wstring size = Utf8ToWide(f4::FormatBytes(d.received));
  if (d.total > 0) size += L" / " + Utf8ToWide(f4::FormatBytes(d.total));
  return size;
}

std::wstring Downloads(const f4::Config& cfg, const std::vector<DownloadView>& items) {
  std::wstring body = ThemeStyle(cfg) + L"<h1>Downloads</h1>";
  if (items.empty()) {
    body += L"<div class=\"card\"><div class=\"empty\">No downloads in this session.</div></div>";
  } else {
    body += L"<div class=\"card\">";
    for (const DownloadView& d : items) {
      body += L"<div class=\"row\"><span class=\"k\">" + EscapeHtml(d.name) + L"</span><span class=\"v\">" +
              EscapeHtml(d.state) + L" &middot; " + EscapeHtml(FormatDownloadSize(d)) + L"</span></div>";
      body += L"<div class=\"row\"><span class=\"v small dim\" style=\"word-break:break-all\">" +
              EscapeHtml(d.path) + L"</span><span style=\"white-space:nowrap\">";
      auto button = [&](const wchar_t* act, const wchar_t* label) {
        body += L"<button data-act=\"" + std::wstring(act) + L"\" data-path=\"" +
                EscapeHtml(d.path) + L"\">" + label + L"</button> ";
      };
      if (d.state == L"in progress") {
        button(L"pause", L"Pause");
        button(L"cancel", L"Cancel");
      } else if (d.state == L"paused" || d.state == L"interrupted") {
        button(L"resume", L"Resume");
        button(L"cancel", L"Cancel");
      } else if (d.state == L"completed") {
        button(L"open", L"Open");
      }
      button(L"folder", L"Show folder");
      body += L"</span></div>";
    }
    body += L"</div>";
  }
  body += Nav();

  std::wstring script = std::wstring(kNavScript) + LR"JS(
document.addEventListener('click', e => {
  const b = e.target.closest('[data-act]');
  if (!b) return;
  const path = b.dataset.path;
  const act = b.dataset.act;
  if (act === 'open') post('f4:openpath:' + path);
  else if (act === 'folder') post('f4:showpath:' + path);
  else post('f4:dl:' + act + ':' + path);
});
)JS";
  return Page(L"Downloads", body, script);
}

std::wstring Settings(const f4::Config& cfg, const PageContext& ctx) {
  std::wstring body = ThemeStyle(cfg) + L"<h1>Settings</h1>";

  body += L"<h2>Appearance</h2><div class=\"card\"><div class=\"row\">"
          L"<span class=\"k\">Theme</span><select id=\"theme\">";
  for (const f4::Theme& t : f4::BuiltinThemes()) {
    body += L"<option value=\"" + Utf8ToWide(t.id) + L"\"" +
            (t.id == cfg.theme ? L" selected" : L"") + L">" + EscapeHtml(Utf8ToWide(t.label)) +
            L"</option>";
  }
  body += L"</select></div></div>";

  body += L"<h2>Search</h2><div class=\"card\"><div class=\"row\">"
          L"<span class=\"k\">Engine</span><select id=\"engine\">";
  for (const f4::SearchEngine& e : f4::SearchEngines()) {
    body += L"<option value=\"" + Utf8ToWide(e.id) + L"\"" +
            (e.id == cfg.searchEngine ? L" selected" : L"") + L">" +
            EscapeHtml(Utf8ToWide(e.label)) + L"</option>";
  }
  body += L"</select></div>";
  body += L"<div class=\"row\"><span class=\"k\">Query URL</span>"
          L"<span class=\"v\" id=\"engineUrl\">" +
          EscapeHtml(Utf8ToWide(f4::EffectiveSearchTemplate(cfg))) + L"</span></div></div>";

  struct Toggle {
    const wchar_t* key;
    const wchar_t* label;
    bool value;
  };
  const Toggle toggles[] = {
      {L"game_mode", L"Detect games automatically", cfg.gameMode},
      {L"dnd", L"Mute tabs and block notifications while gaming", cfg.dndInGameMode},
      {L"suspend_background", L"Park background tabs during game mode", cfg.suspendBackground},
      {L"switch_workspace", L"Apply per-game tab sets", cfg.switchWorkspace},
      {L"lower_priority", L"Lower browser priority while gaming", cfg.lowerPriorityInGameMode},
      {L"restore_session", L"Restore tabs on start", cfg.restoreSession},
  };
  body += L"<h2>Game mode and startup</h2><div class=\"card\">";
  for (const Toggle& t : toggles) {
    body += L"<label class=\"row\"><span class=\"k\">" + std::wstring(t.label) +
            L"</span><input type=\"checkbox\" id=\"" + t.key + L"\"" + Checked(t.value) +
            L"></label>";
  }
  body += L"<div class=\"row\"><span class=\"k\">Game detection interval (ms)</span>"
          L"<input id=\"poll_ms\" type=\"number\" min=\"250\" max=\"30000\" step=\"50\" "
          L"style=\"width:110px\" value=\"" +
          std::to_wstring(cfg.pollMs) + L"\"></div>";
  body += L"<div class=\"row\"><span class=\"k\">Auto-park idle tabs after (minutes, 0 = off)</span>"
          L"<input id=\"discard_after\" type=\"number\" min=\"0\" max=\"1440\" step=\"1\" "
          L"style=\"width:110px\" value=\"" +
          std::to_wstring(cfg.discardAfterMinutes) + L"\"></div>";
  body += L"</div>";

  body += L"<h2>Games</h2><div class=\"card\">";
  if (cfg.games.empty()) {
    body += L"<div class=\"empty\">No game rules yet.</div>";
  } else {
    for (const f4::GameRule& g : cfg.games) {
      body += L"<div class=\"row\"><span class=\"k\">" + EscapeHtml(Utf8ToWide(g.exePattern)) +
              L"</span><span class=\"v\">" +
              (g.workspace.empty() ? L"<span class=\"dim\">no workspace</span>"
                                   : EscapeHtml(Utf8ToWide(g.workspace))) +
              L"</span></div>";
    }
  }
  body += L"</div><p><button id=\"steam\">Scan Steam library</button></p>";

  body += L"<h2>Privacy</h2><div class=\"card\">";
  body += L"<div class=\"row\"><span class=\"k\">Cookies and site data</span>"
          L"<button id=\"clearcookies\">Clear cookies</button></div>";
  body += L"<div class=\"row\"><span class=\"k\">Cache</span>"
          L"<button id=\"clearcache\">Clear cache</button></div>";
  body += L"<div class=\"row\"><span class=\"k\">Browsing history</span>"
          L"<button id=\"clearhistory\">Clear history</button></div>";
  body += L"<div class=\"row\"><span class=\"k\">Per-site cookies</span><span>"
          L"<input id=\"site\" placeholder=\"example.com\" style=\"width:170px;padding:7px 10px\"> "
          L"<button id=\"clearsite\">Clear now</button> "
          L"<button id=\"forget\">Forget on start</button></span></div>";
  for (const std::string& site : cfg.forgetSites) {
    const std::wstring host = EscapeHtml(Utf8ToWide(site));
    body += L"<div class=\"row\"><span class=\"k\">Forget on start: " + host + L"</span>"
            L"<button data-forget=\"" + host +
            L"\" style=\"padding:4px 10px;font-size:12px\">Remove</button></div>";
  }
  body += L"</div>";
  body += L"<div class=\"muted\">Cookies live in the profile under the data folder. "
          L"Clearing them signs you out of sites.</div>";

  body += L"<h2>Storage</h2><div class=\"card\">";  body += L"<div class=\"row\"><span class=\"k\">Mode</span><span class=\"v\">" +
          std::wstring(ctx.portable ? L"Portable" : L"Installed") + L"</span></div>";
  body += L"<div class=\"row\"><span class=\"k\">Data folder</span>"
          L"<span class=\"v\" style=\"word-break:break-all\">" +
          EscapeHtml(ctx.dataRoot.empty() ? ctx.configPath : ctx.dataRoot) + L"</span></div></div>";
  body += L"<p><button id=\"openconfig\">Open config file</button> "
          L"<button id=\"reload\">Reload from disk</button></p>";
  body += L"<div id=\"status\" class=\"status muted\">Changes save immediately.</div>";
  body += L"<div class=\"muted\">Chromium " + EscapeHtml(ctx.engineVersion) +
          L" &middot; no account, no sync, no telemetry.</div>";
  body += Nav();

  std::wstring script = std::wstring(kNavScript) + LR"JS(
const status = document.getElementById('status');
function report(ok, msg) {
  status.textContent = msg;
  status.style.color = ok ? '' : 'var(--danger)';
}
for (const el of document.querySelectorAll('select, input')) {
  el.addEventListener('change', () => {
    const v = el.type === 'checkbox' ? (el.checked ? '1' : '0') : el.value;
    post('f4:set:' + el.id + '=' + v);
  });
}
document.getElementById('openconfig').addEventListener('click',
  () => post('f4:openconfig'));
document.getElementById('reload').addEventListener('click',
  () => post('f4:reload'));
document.getElementById('steam').addEventListener('click', () => {
  report(true, 'Scanning Steam library...');
  post('f4:steamscan');
});
for (const [id, message] of [['clearcookies', 'f4:clearcookies'], ['clearcache', 'f4:clearcache'],
                             ['clearhistory', 'f4:clearhistory']]) {
  const el = document.getElementById(id);
  if (el) el.addEventListener('click', () => post(message));
}
const site = document.getElementById('site');
const siteValue = () => site ? site.value.trim() : '';
const clearSite = document.getElementById('clearsite');
if (clearSite) clearSite.addEventListener('click', () => {
  if (siteValue()) post('f4:clearsite:' + siteValue());
});
const forget = document.getElementById('forget');
if (forget) forget.addEventListener('click', () => {
  if (siteValue()) post('f4:forget:' + siteValue());
});
for (const b of document.querySelectorAll('[data-forget]'))
  b.addEventListener('click', () => post('f4:forgetdel:' + b.dataset.forget));
chrome.webview.addEventListener('message', e => {
  const d = e.data;
  if (!d) return;
  if (d.f4notice) { report(true, d.f4notice); return; }
  if (!d.f4saved) return;
  if (d.error) { report(false, d.error); return; }
  if (d.engineUrl) document.getElementById('engineUrl').textContent = d.engineUrl;
  if (typeof d.steamAdded === 'number' && d.steamAdded >= 0) {
    report(true, d.steamAdded === 0 ? 'No new games found.' : 'Added ' + d.steamAdded + ' game(s).');
    return;
  }
  report(true, 'Saved.');
});
)JS";
  return Page(L"Settings", body, script);
}

std::wstring About(const f4::Config& cfg, const std::wstring& version,
                   const std::wstring& engineVersion) {
  std::wstring body = ThemeStyle(cfg) + LR"HTML(
<h1>For4er</h1>
<div class="card">
  <div class="row"><span class="k">Version</span><span class="v">)HTML" +
                      EscapeHtml(version) + LR"HTML(</span></div>
  <div class="row"><span class="k">Engine</span><span class="v">Chromium via WebView2</span></div>
  <div class="row"><span class="k">Runtime</span><span class="v">)HTML" +
                      EscapeHtml(engineVersion) + LR"HTML(</span></div>
</div>
<h2>What this is</h2>
<div class="card">
  <p style="margin:0 0 10px">A browser for people who play games. It gets out of the way:
  no feed, no store, no popups, no account, no telemetry.</p>
  <p style="margin:0">Game mode parks tabs and mutes audio while a game runs, and shows you the
  megabytes it actually freed instead of a fake limiter dial.</p>
</div>
<div class="muted">Built with C++20. Rendering by Chromium.</div>
)HTML";
  return Page(L"About", body);
}

std::wstring Stats(const f4::Config& cfg) {
  std::wstring body = ThemeStyle(cfg) + LR"HTML(
<h1>Live usage</h1>
<div class="card">
  <div class="row"><span class="k">Browser memory (private)</span><span class="v" id="ram">--</span></div>
  <div class="row"><span class="k">CPU (all browser processes)</span><span class="v" id="cpu">--</span></div>
  <div class="row"><span class="k">Processes</span><span class="v" id="procs">--</span></div>
  <div class="row"><span class="k">Tabs</span><span class="v" id="tabs">--</span></div>
  <div class="row"><span class="k">Parked tabs</span><span class="v" id="parked">--</span></div>
  <div class="row"><span class="k">Game mode</span><span class="v" id="game">--</span></div>
</div>
<div class="muted">Numbers come from the OS process tree, not from an estimate.</div>
)HTML";
  std::wstring script = std::wstring(kNavScript) + LR"JS(
chrome.webview.addEventListener('message', e => {
  const d = e.data;
  if (!d || !d.f4stats) return;
  document.getElementById('ram').textContent = d.ram;
  document.getElementById('cpu').textContent = d.cpu;
  document.getElementById('procs').textContent = d.procs;
  document.getElementById('tabs').textContent = d.tabs;
  document.getElementById('parked').textContent = d.parked;
  document.getElementById('game').textContent = d.game;
});
setInterval(() => post('f4:stats'), 800);
post('f4:stats');
)JS";
  return Page(L"Live usage", body + Nav(), script);
}

}  // namespace

std::wstring BuildInternalPage(const std::string& page, const PageContext& ctx) {
  const f4::Config& cfg = *ctx.cfg;
  if (page == "settings") return Settings(cfg, ctx);
  if (page == "about") return About(cfg, ctx.version, ctx.engineVersion);
  if (page == "stats") return Stats(cfg);
  if (page == "history") {
    static const std::vector<f4::HistoryEntry> kEmpty;
    return History(cfg, ctx.history ? *ctx.history : kEmpty);
  }
  if (page == "bookmarks") {
    static const std::vector<f4::HistoryEntry> kEmpty;
    return Bookmarks(cfg, ctx.bookmarks ? *ctx.bookmarks : kEmpty);
  }
  if (page == "restore") return Restore(cfg, ctx.restoreTabs);
  if (page == "extensions") return ExtensionPage(cfg, ctx);
  if (page == "downloads") {
    static const std::vector<DownloadView> kEmpty;
    return Downloads(cfg, ctx.downloads ? *ctx.downloads : kEmpty);
  }
  static const std::vector<f4::HistoryEntry> kNoHistory;
  return NewTab(cfg, ctx.history ? *ctx.history : kNoHistory);
}

}  // namespace f4w
