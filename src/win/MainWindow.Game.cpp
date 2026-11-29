#include <algorithm>
#include <cstdio>

#include "core/format.h"
#include "core/tabs.h"
#include "core/url.h"
#include "win/MainWindow.h"
#include "win/Power.h"
#include "win/ProcStats.h"
#include "win/Text.h"

namespace f4w {

void MainWindow::OnGameTick() {
  if (GetTickCount64() < manualUntil_) return;

  if (!cfg_.gameMode) {
    if (gameActive_) ExitGameMode();
    return;
  }

  const std::wstring exe = FindRunningGameExe(cfg_.games);
  const f4::GameRule* rule = nullptr;
  if (!exe.empty()) rule = f4::MatchProcess(cfg_.games, WideToUtf8(exe));

  const auto transition = game_.Observe(rule);
  if (transition == f4::GameModeEngine::Transition::Entered) EnterGameMode(game_.current());
  else if (transition == f4::GameModeEngine::Transition::Exited) ExitGameMode();
}

void MainWindow::EnterGameMode(const f4::GameRule& rule) {
  if (gameActive_) return;
  gameActive_ = true;
  gameRule_ = rule;
  gameBaselineBytes_ = metrics_.privateBytes;
  parkedCount_ = 0;

  if (cfg_.lowerPriorityInGameMode) SetEcoMode(true);

  workspaceSwapped_ = false;
  if (cfg_.switchWorkspace && !rule.workspace.empty()) {
    if (const f4::Workspace* ws = cfg_.FindWorkspace(rule.workspace)) {
      if (!ws->tabs.empty()) {
        preGameTabs_ = TabUrls();
        std::vector<std::wstring> urls;
        urls.reserve(ws->tabs.size());
        for (const std::string& tab : ws->tabs) urls.push_back(Utf8ToWide(tab));
        ReplaceTabs(urls);
        workspaceSwapped_ = true;
      }
    }
  }

  RefreshTabVisibility();
  SampleMetrics();

  const std::wstring label = Utf8ToWide(rule.label.empty() ? rule.exePattern : rule.label);
  if (cfg_.dndInGameMode) {
    SetToast(L"Game mode · " + label + L" — audio muted, " + std::to_wstring(parkedCount_) +
             L" tabs parked");
  } else {
    SetToast(L"Game mode · " + label);
  }
  PushStatsToAll();
}

void MainWindow::ExitGameMode() {
  if (!gameActive_) return;
  const int parked = parkedCount_;
  gameActive_ = false;

  if (cfg_.lowerPriorityInGameMode) SetEcoMode(false);
  for (auto& tab : tabs_) SetParked(*tab, false);
  RefreshTabVisibility();

  const f4::Savings savings{gameBaselineBytes_, metrics_.privateBytes, parked};
  gameBaselineBytes_ = 0;

  std::wstring message = L"Game mode off";
  const uint64_t freed = f4::FreedBytes(savings);
  if (freed > 0) message += L" · " + Utf8ToWide(f4::FormatBytes(freed)) + L" stayed out of the game";
  else message += L" · no tabs were parked";

  if (workspaceSwapped_) {
    const std::vector<std::wstring> restore = preGameTabs_;
    workspaceSwapped_ = false;
    preGameTabs_.clear();
    ReplaceTabs(restore);
  }

  SetToast(message);
  PushStatsToAll();
}

void MainWindow::ToggleManualGameMode() {
  manualUntil_ = GetTickCount64() + 30000;
  if (gameActive_) {
    ExitGameMode();
    game_.Reset();
  } else {
    f4::GameRule rule;
    rule.exePattern = "manual";
    rule.label = "Manual";
    EnterGameMode(rule);
    game_.Reset();
  }
}

void MainWindow::SampleMetrics() {
  const std::vector<f4::ProcSample> procs = f4w::SampleProcessTree();
  const ULONGLONG now = GetTickCount64();
  uint64_t elapsed100ns = 0;
  if (prevSampleTick_ != 0 && now > prevSampleTick_)
    elapsed100ns = static_cast<uint64_t>(now - prevSampleTick_) * 10000ull;

  metrics_ = f4::Aggregate(procs, prevCpu100ns_, elapsed100ns);
  metrics_.cpuPercent = std::clamp(metrics_.cpuPercent, 0.0, 400.0);

  uint64_t totalCpu = 0;
  for (const f4::ProcSample& p : procs) totalCpu += p.cpuTime100ns;
  prevCpu100ns_ = totalCpu;
  prevSampleTick_ = now;

  if (hwnd_) {
    const RECT hud = {hudRect_.x, hudRect_.y, hudRect_.x + hudRect_.w, hudRect_.y + hudRect_.h};
    InvalidateRect(hwnd_, &hud, FALSE);
  }
}

void MainWindow::PushStatsTo(Tab& tab) {
  if (!tab.webview) return;
  std::wstring game = L"off";
  if (gameActive_)
    game = Utf8ToWide(gameRule_.label.empty() ? gameRule_.exePattern : gameRule_.label);
  for (wchar_t& c : game)
    if (c == L'"' || c == L'\\') c = L'\'';

  wchar_t json[640];
  swprintf(json, 640,
           L"{\"f4stats\":true,\"ram\":\"%s\",\"cpu\":\"%s\",\"procs\":\"%d\",\"tabs\":\"%d\","
           L"\"parked\":\"%d\",\"game\":\"%s\"}",
           Utf8ToWide(f4::FormatBytes(metrics_.privateBytes)).c_str(),
           Utf8ToWide(f4::FormatPercent(metrics_.cpuPercent)).c_str(), metrics_.processCount,
           static_cast<int>(tabs_.size()), parkedCount_, game.c_str());
  tab.webview->PostWebMessageAsJson(json);
}

void MainWindow::PushStatsToAll() {
  for (auto& tab : tabs_) PushStatsTo(*tab);
}

void MainWindow::DiscardIdleTabs() {
  if (gameActive_ || cfg_.discardAfterMinutes <= 0 || tabs_.empty()) return;
  const uint64_t now = GetTickCount64();
  std::vector<f4::TabActivity> activity;
  activity.reserve(tabs_.size());
  for (const auto& tab : tabs_) activity.push_back({tab->id, tab->lastActiveMs});

  const uint64_t idleMs = static_cast<uint64_t>(cfg_.discardAfterMinutes) * 60000ull;
  bool changed = false;
  for (uint64_t id : f4::SelectTabsToPark(activity, now, idleMs, activeId_, 8)) {
    Tab* tab = FindTab(id);
    if (!tab) continue;
    if (tab->parked) continue;
    SetParked(*tab, true);
    changed = true;
  }
  if (!changed) return;

  parkedCount_ = 0;
  for (const auto& tab : tabs_)
    if (tab->parked) ++parkedCount_;
  InvalidateChrome();
}

void MainWindow::MaybeSaveSession() {
  std::wstring signature;
  for (const auto& tab : tabs_) {
    if (tab->url.empty()) continue;
    if (f4::IsInternalUrl(WideToUtf8(tab->url))) continue;
    signature += tab->url;
    signature.push_back(L'\n');
  }
  if (signature == sessionSignature_) return;
  sessionSignature_ = signature;
  if (!selftest_) SaveSession();
}

}  // namespace f4w
