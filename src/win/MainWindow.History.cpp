#include <algorithm>

#include "core/history.h"
#include "core/url.h"
#include "win/MainWindow.h"
#include "win/Store.h"
#include "win/Text.h"

namespace f4w {
namespace {

std::wstring HistoryPath() { return Paths().dataRoot + L"\\history.tsv"; }

}  // namespace

void MainWindow::LoadHistory() {
  bool ok = false;
  const std::string text = ReadFileUtf8(HistoryPath(), &ok);
  if (!ok) return;
  history_ = f4::ParseHistory(text);
  if (history_.size() > 5000) history_.resize(5000);
}

void MainWindow::SaveHistory() {
  historyDirty_ = false;
  WriteFileUtf8(HistoryPath(), f4::SerializeHistory(history_));
}

void MainWindow::RecordHistory(Tab& tab) {
  const std::string url = WideToUtf8(tab.url);
  if (url.rfind("http", 0) != 0) return;  // internal pages and about: are not history

  f4::HistoryEntry entry;
  entry.timeMs = NowUnixMs();
  entry.url = url;
  entry.title = WideToUtf8(tab.title.empty() ? tab.url : tab.title);
  f4::PushHistory(&history_, std::move(entry));
  historyDirty_ = true;
}

void MainWindow::ClearHistory() {
  history_.clear();
  SaveHistory();
  if (Tab* tab = ActiveTab()) {
    if (f4::InternalPage(WideToUtf8(tab->url)) == "history") Navigate(*tab, tab->url);
  }
}

}  // namespace f4w
