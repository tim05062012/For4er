#include "win/InternalPages.h"

#include <string>

#include "win/Text.h"

namespace f4w {
namespace {

const wchar_t* kCss = LR"CSS(
:root{
  --bg:#0f1115; --card:#161a22; --line:#242a36; --text:#e7e9f0;
  --dim:#8b93a7; --accent:#7c5cff; --ok:#37d67a;
}
*{box-sizing:border-box}
html,body{margin:0;height:100%}
body{
  background:var(--bg); color:var(--text);
  font:15px/1.5 "Segoe UI",system-ui,sans-serif;
  display:flex; align-items:center; justify-content:center;
  -webkit-font-smoothing:antialiased;
}
.wrap{width:min(760px,92vw)}
h1{font-size:15px;font-weight:600;letter-spacing:.08em;text-transform:uppercase;color:var(--dim);margin:0 0 18px}
h2{font-size:13px;font-weight:600;color:var(--dim);text-transform:uppercase;letter-spacing:.06em;margin:22px 0 10px}
a{color:var(--accent);text-decoration:none}
a:hover{text-decoration:underline}
.card{background:var(--card);border:1px solid var(--line);border-radius:12px;padding:16px 18px}
.row{display:flex;justify-content:space-between;gap:18px;padding:9px 0;border-bottom:1px solid var(--line);font-size:14px}
.row:last-child{border-bottom:0}
.k{color:var(--dim)}
.v{font-variant-numeric:tabular-nums}
input{
  width:100%;background:#0b0d12;border:1px solid var(--line);border-radius:10px;
  color:var(--text);font:inherit;padding:12px 14px;outline:none
}
input:focus{border-color:var(--accent)}
button{
  background:transparent;border:1px solid var(--line);border-radius:8px;color:var(--text);
  font:inherit;font-size:13px;padding:8px 14px;cursor:pointer
}
button:hover{border-color:var(--accent);color:#fff}
.muted{color:var(--dim);font-size:13px;margin-top:14px}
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

std::wstring NewTab(const f4::Config& cfg) {
  (void)cfg;
  std::wstring body = LR"HTML(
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

std::wstring Settings(const f4::Config& cfg, const std::wstring& configPath, const std::wstring& engine) {
  auto flag = [](bool b) { return b ? L"on" : L"off"; };
  std::wstring body = L"<h1>Settings</h1><div class=\"card\">";
  auto row = [&](const wchar_t* k, const std::wstring& v) {
    body += L"<div class=\"row\"><span class=\"k\">" + std::wstring(k) +
            L"</span><span class=\"v\">" + EscapeHtml(v) + L"</span></div>";
  };
  row(L"Homepage", Utf8ToWide(cfg.homepage));
  row(L"Search", Utf8ToWide(cfg.search));
  row(L"Game mode", flag(cfg.gameMode));
  row(L"Park background tabs", flag(cfg.suspendBackground));
  row(L"Per-game workspaces", flag(cfg.switchWorkspace));
  row(L"Do not disturb", flag(cfg.dndInGameMode));
  row(L"Lower priority while gaming", flag(cfg.lowerPriorityInGameMode));
  row(L"Engine", engine);
  body += L"</div><h2>Config file</h2><div class=\"card\"><div class=\"row\">";
  body += L"<span class=\"v\" style=\"word-break:break-all\">" + EscapeHtml(configPath) + L"</span></div>";
  body += L"</div><p><button onclick=\"chrome.webview.postMessage('f4:openconfig')\">Open config file</button> ";
  body += L"<button onclick=\"chrome.webview.postMessage('f4:reload')\">Reload settings from disk</button></p>";
  body += L"<div class=\"muted\">Changes are read at startup or on reload. No account, no sync, no telemetry.</div>";
  return Page(L"Settings", body);
}

std::wstring About(const std::wstring& version, const std::wstring& engineVersion) {
  std::wstring body = LR"HTML(
<h1>For4er</h1>
<div class="card">
  <div class="row"><span class="k">Version</span><span class="v">)HTML" +
                      EscapeHtml(version) + LR"HTML(</span></div>
  <div class="row"><span class="k">Engine</span><span class="v">Chromium via WebView2 </span></div>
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

std::wstring Stats() {
  std::wstring body = LR"HTML(
<h1>Live usage</h1>
<div class="card">
  <div class="row"><span class="k">Browser memory (working set)</span><span class="v" id="ram">--</span></div>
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
                               const std::wstring& version) {
  if (page == "settings") return Settings(cfg, configPath, engineVersion);
  if (page == "about") return About(version, engineVersion);
  if (page == "stats") return Stats();
  return NewTab(cfg);
}

}  // namespace f4w
