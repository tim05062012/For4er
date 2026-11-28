#include <cstdio>

#include "core/format.h"
#include "version.h"
#include "win/MainWindow.h"
#include "win/Store.h"
#include "win/Text.h"

namespace f4w {

void MainWindow::StartSelftest(const std::wstring& outPath) {
  selftest_ = true;
  selftestOut_ = outPath;
  selftestPhase_ = 0;
  selftestPhaseAt_ = GetTickCount64();
}

void MainWindow::SelftestTick() {
  const ULONGLONG now = GetTickCount64();
  const ULONGLONG elapsed = now - selftestPhaseAt_;

  if (selftestPhase_ == 0) {
    if (!envReady_ && elapsed < 20000) return;
    if (!envReady_) {
      FinishSelftest(false, L"environment-timeout");
      return;
    }
    bool allReady = tabs_.size() >= 3;
    for (const auto& tab : tabs_)
      if (!tab->ready || !tab->navigated) allReady = false;
    if (!allReady && elapsed < 20000) return;
    if (!allReady) {
      FinishSelftest(false, L"tabs-not-ready");
      return;
    }
    selftestPhase_ = 1;
    selftestPhaseAt_ = now;
    return;
  }

  if (selftestPhase_ == 1) {
    // Exercise the interactive paths that no pure unit test can reach.
    auto check = [this](bool ok) {
      ++checksTotal_;
      if (ok) ++checksPassed_;
    };

    int navigated = 0;
    bool sawTitle = false;
    for (const auto& tab : tabs_) {
      if (tab->navigated) ++navigated;
      if (!tab->title.empty() && tab->title != L"New tab") sawTitle = true;
    }
    check(navigated == static_cast<int>(tabs_.size()));
    check(sawTitle);

    const size_t beforeOpen = tabs_.size();
    AddTab(L"for4er://about", true);
    check(tabs_.size() == beforeOpen + 1);

    const uint64_t previousActive = activeId_;
    SelectTab(0);
    check(activeId_ != previousActive);

    const size_t beforeClose = tabs_.size();
    if (!tabs_.empty()) {
      const uint64_t victim = tabs_.back()->id;
      CloseTab(victim);
      check(tabs_.size() == beforeClose - 1);
      check(FindTab(victim) == nullptr);
    }

    ReplaceTabs({L"for4er://newtab", L"for4er://stats"});
    check(tabs_.size() == 2);

    f4::GameRule rule;
    rule.exePattern = "selftest";
    rule.label = "Selftest";
    EnterGameMode(rule);
    check(gameActive_);
    check(parkedCount_ >= 1);
    ExitGameMode();
    check(!gameActive_);
    check(parkedCount_ == 0);

    selftestPhase_ = 2;
    selftestPhaseAt_ = now;
    return;
  }

  if (selftestPhase_ == 2) {
    if (elapsed < 1000) return;
    SampleMetrics();
    FinishSelftest(true, checksPassed_ == checksTotal_ ? L"ok" : L"checks-failed");
  }
}

void MainWindow::FinishSelftest(bool ok, const std::wstring& detail) {
  selftestOk_ = ok && checksPassed_ == checksTotal_ && checksTotal_ > 0;
  int ready = 0;
  for (const auto& tab : tabs_)
    if (tab->ready) ++ready;

  wchar_t json[1024];
  swprintf(json, 1024,
           L"{\"ok\":%s,\"detail\":\"%s\",\"version\":\"%s\",\"tabs\":%d,\"ready\":%d,"
           L"\"checks\":%d,\"checksPassed\":%d,\"readyMs\":%d,\"workingSetBytes\":%llu,"
           L"\"privateBytes\":%llu,\"cpuPercent\":%.1f,\"processes\":%d,\"engine\":\"%s\"}",
           selftestOk_ ? L"true" : L"false", detail.c_str(),
           Utf8ToWide(FOR4ER_VERSION).c_str(), static_cast<int>(tabs_.size()), ready,
           checksTotal_, checksPassed_, firstReadyMs_,
           static_cast<unsigned long long>(metrics_.workingSetBytes),
           static_cast<unsigned long long>(metrics_.privateBytes), metrics_.cpuPercent,
           metrics_.processCount, api_.RuntimeVersion().c_str());
  WriteFileUtf8(selftestOut_, WideToUtf8(json));

  selftest_ = false;
  selftestPhase_ = 3;
  if (hwnd_) DestroyWindow(hwnd_);
}

}  // namespace f4w
