#include "win/MainWindow.h"

#include <commctrl.h>

#include <iterator>

namespace f4w {
namespace {

// Injected into the page. Idempotent: the guard makes repeated injections cheap.
// Marks matches with <mark class="f4-find">, reports counts through postMessage.
const wchar_t* kFindScript = LR"JS(
(function () {
  if (window.__f4find) return;
  var marks = [], idx = -1, query = '';
  function clear() {
    for (var i = 0; i < marks.length; i++) {
      var m = marks[i], p = m.parentNode;
      if (!p) continue;
      while (m.firstChild) p.insertBefore(m.firstChild, m);
      p.removeChild(m);
      p.normalize();
    }
    marks = []; idx = -1; query = '';
  }
  function report() {
    if (window.chrome && chrome.webview)
      chrome.webview.postMessage('f4:find:' + marks.length + ':' + (idx >= 0 ? idx + 1 : 0));
  }
  function find(text) {
    clear();
    query = text || '';
    if (!query) { report(); return; }
    var body = document.body;
    if (!body) { report(); return; }
    var walker = document.createTreeWalker(body, NodeFilter.SHOW_TEXT, {
      acceptNode: function (node) {
        if (!node.nodeValue || !node.nodeValue.trim()) return NodeFilter.FILTER_REJECT;
        var tag = node.parentNode && node.parentNode.nodeName;
        if (tag === 'SCRIPT' || tag === 'STYLE' || tag === 'NOSCRIPT' || tag === 'TEXTAREA')
          return NodeFilter.FILTER_REJECT;
        return NodeFilter.FILTER_ACCEPT;
      }
    });
    var nodes = [], n;
    while ((n = walker.nextNode())) nodes.push(n);
    var needle = query.toLowerCase();
    for (var i = 0; i < nodes.length; i++) {
      var node = nodes[i];
      var value = node.nodeValue, lower = value.toLowerCase();
      var from = 0, pos, last = 0, found = false;
      var frag = document.createDocumentFragment();
      while ((pos = lower.indexOf(needle, from)) !== -1) {
        found = true;
        frag.appendChild(document.createTextNode(value.slice(last, pos)));
        var mark = document.createElement('mark');
        mark.className = 'f4-find';
        mark.style.background = '#facc15';
        mark.style.color = '#111';
        mark.style.borderRadius = '2px';
        mark.textContent = value.slice(pos, pos + needle.length);
        frag.appendChild(mark);
        marks.push(mark);
        last = pos + needle.length;
        from = last;
      }
      if (found) {
        frag.appendChild(document.createTextNode(value.slice(last)));
        node.parentNode.replaceChild(frag, node);
      }
    }
    idx = marks.length ? 0 : -1;
    if (idx === 0) highlight();
    report();
  }
  function highlight() {
    for (var i = 0; i < marks.length; i++) {
      marks[i].style.background = i === idx ? '#7c5cff' : '#facc15';
      marks[i].style.color = i === idx ? '#fff' : '#111';
    }
    if (idx >= 0) marks[idx].scrollIntoView({block: 'center'});
  }
  function step(delta) {
    if (!marks.length) return;
    idx = (idx + delta + marks.length) % marks.length;
    highlight();
    report();
  }
  window.__f4find = find;
  window.__f4step = step;
  window.__f4clear = clear;
})();
)JS";

std::wstring JsLiteral(const std::wstring& text) {
  std::wstring out;
  out.reserve(text.size() + 8);
  out.push_back(L'\'');
  for (wchar_t c : text) {
    if (c == L'\\' || c == L'\'') {
      out.push_back(L'\\');
      out.push_back(c);
    } else if (c == L'\n') {
      out += L"\\n";
    } else if (c == L'\r') {
      out += L"\\r";
    } else if (c == 0x2028 || c == 0x2029) {
      out.push_back(L' ');
    } else {
      out.push_back(c);
    }
  }
  out.push_back(L'\'');
  return out;
}

}  // namespace

void MainWindow::ShowFind(bool show) {
  if (!show) {
    if (findEdit_) SetWindowTextW(findEdit_, L"");
    if (findOn_) {
      if (Tab* tab = ActiveTab()) {
        if (tab->webview) tab->webview->ExecuteScript(L"window.__f4clear && window.__f4clear()", nullptr);
      }
    }
    findOn_ = false;
    findTotal_ = 0;
    findIndex_ = 0;
    Layout();
    ApplyBounds();
    InvalidateChrome();
    if (Tab* tab = ActiveTab())
      if (tab->controller) tab->controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
    return;
  }

  if (chromeHidden_) chromeHidden_ = false;
  findOn_ = true;
  Layout();
  ApplyBounds();
  if (Tab* tab = ActiveTab())
    if (tab->webview) tab->webview->ExecuteScript(kFindScript, nullptr);
  if (findEdit_) {
    SetFocus(findEdit_);
    SendMessageW(findEdit_, EM_SETSEL, 0, -1);
  }
  InvalidateChrome();
}

void MainWindow::ApplyFindQuery() {
  if (!findEdit_) return;
  wchar_t buffer[512]{};
  GetWindowTextW(findEdit_, buffer, static_cast<int>(std::size(buffer)));
  findQuery_ = buffer;
  findTotal_ = 0;
  findIndex_ = 0;

  if (Tab* tab = ActiveTab()) {
    if (tab->webview) {
      tab->webview->ExecuteScript(kFindScript, nullptr);
      const std::wstring js = L"window.__f4find(" + JsLiteral(findQuery_) + L")";
      tab->webview->ExecuteScript(js.c_str(), nullptr);
    }
  }
  InvalidateChrome();
}

void MainWindow::FindStep(int delta) {
  if (!findOn_) return;
  if (Tab* tab = ActiveTab()) {
    if (tab->webview) {
      const std::wstring js = L"window.__f4step(" + std::to_wstring(delta) + L")";
      tab->webview->ExecuteScript(js.c_str(), nullptr);
    }
  }
}

void MainWindow::UpdateFindLabel() { InvalidateChrome(); }

LRESULT CALLBACK MainWindow::FindProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id,
                                      DWORD_PTR ref) {
  auto* self = reinterpret_cast<MainWindow*>(ref);
  if (self && msg == WM_KEYDOWN) {
    if (wp == VK_ESCAPE) {
      self->ShowFind(false);
      return 0;
    }
    if (wp == VK_RETURN) {
      const bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
      self->FindStep(shift ? -1 : 1);
      return 0;
    }
  }
  if (msg == WM_CHAR && (wp == VK_RETURN || wp == VK_ESCAPE)) return 0;
  return DefSubclassProc(hwnd, msg, wp, lp);
}

}  // namespace f4w
