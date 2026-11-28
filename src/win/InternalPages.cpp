#include "win/InternalPages.h"

#include <string>

#include "core/search.h"
#include "core/theme.h"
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
.wrap{width:min(760px,92vw);padding:32px 0}
h1{font-size:15px;font-weight:600;letter-spacing:.08em;text-transform:uppercase;color:var(--dim);margin:0 0 18px}
h2{font-size:13px;font-weight:600;color:var(--dim);text-transform:uppercase;letter-spacing:.06em;margin:22px 0 10px}
a{color:var(--accent);text-decoration:none}
a:hover{text-decoration:underline}
.card{background:var(--card);border:1px solid var(--line);border-radius:12px;padding:8px 18px}
.row{display:flex;justify-content:space-between;align-items:center;gap:18px;padding:10px 0;border-bottom:1px solid var(--line);font-size:14px}
.row:last-child{border-bottom:0}
.k{color:var(--dim)}
.v{font-variant-numeric:tabular-nums;text-align:right}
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

std::wstring NewTab(const f4::Config& cfg) {
  std::wstring body = ThemeStyle(cfg) + LR"HTML(
<h1>For4er</h1>
<input id="q" placeholder="Search or enter address" autofocus
       autocomplete="off" spellcheck="false">
<div class="muted">
  Ctrl+T new tab &middot; Ctrl+L address bar &middot; Ctrl+Shift+G game mode &middot;
  <a href="#" onclick="post('f4:goto:for4er://settings');return false">settings</a>
</div>
)HTML";
  std::wstring script = LR"JS(
function post(m){ chrome.webview.postMessage(m); }
const q = document.getElementById('q');
q.addEventListener('keydown', e => {
  if (e.key === 'Enter' && q.value.trim()) post('f4:search:' + q.value);
});
)JS";
  return Page(L"New tab", body, script);
}

std::wstring Settings(const f4::Config& cfg, const std::wstring& configPath,
                      const std::wstring& engineVersion, bool portable,
                      const std::wstring& dataRoot) {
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
          std::to_wstring(cfg.pollMs) + L"\"></div></div>";

  body += L"<h2>Config file</h2><div class=\"card\">";
  body += L"<div class=\"row\"><span class=\"k\">Mode</span><span class=\"v\">" +
          std::wstring(portable ? L"Portable" : L"Installed") + L"</span></div>";
  body += L"<div class=\"row\"><span class=\"k\">Data folder</span>"
          L"<span class=\"v\" style=\"word-break:break-all\">" +
          EscapeHtml(dataRoot.empty() ? configPath : dataRoot) + L"</span></div></div>";
  body += L"<p><button id=\"openconfig\">Open config file</button> "
          L"<button id=\"reload\">Reload from disk</button></p>";
  body += L"<div id=\"status\" class=\"status muted\">Changes save immediately.</div>";
  body += L"<div class=\"muted\">Chromium " + EscapeHtml(engineVersion) +
          L" &middot; no account, no sync, no telemetry.</div>";

  std::wstring script = LR"JS(
const status = document.getElementById('status');
function report(ok, msg) {
  status.textContent = msg;
  status.style.color = ok ? '' : 'var(--danger)';
}
for (const el of document.querySelectorAll('select, input')) {
  el.addEventListener('change', () => {
    const v = el.type === 'checkbox' ? (el.checked ? '1' : '0') : el.value;
    chrome.webview.postMessage('f4:set:' + el.id + '=' + v);
  });
}
document.getElementById('openconfig').addEventListener('click',
  () => chrome.webview.postMessage('f4:openconfig'));
document.getElementById('reload').addEventListener('click',
  () => chrome.webview.postMessage('f4:reload'));
chrome.webview.addEventListener('message', e => {
  const d = e.data;
  if (!d || !d.f4saved) return;
  if (d.error) { report(false, d.error); return; }
  if (d.engineUrl) document.getElementById('engineUrl').textContent = d.engineUrl;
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
  <div class="row"><span class="k">Game mode</span><span class="v" id="game">--</span></div>
  <div class="row"><span class="k">Parked tabs</span><span class="v" id="parked">--</span></div>
</div>
<div class="muted">Numbers come from the OS process tree, not from an estimate.</div>
)HTML";
  std::wstring script = LR"JS(
function post(m){ chrome.webview.postMessage(m); }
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
  return Page(L"Live usage", body, script);
}

}  // namespace

std::wstring BuildInternalPage(const std::string& page, const f4::Config& cfg,
                               const std::wstring& configPath, const std::wstring& engineVersion,
                               const std::wstring& version, bool portable,
                               const std::wstring& dataRoot) {
  if (page == "settings") return Settings(cfg, configPath, engineVersion, portable, dataRoot);
  if (page == "about") return About(cfg, version, engineVersion);
  if (page == "stats") return Stats(cfg);
  return NewTab(cfg);
}

}  // namespace f4w
