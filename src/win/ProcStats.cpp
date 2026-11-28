#include "win/ProcStats.h"

#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>

#include <unordered_map>

#include "core/game.h"
#include "win/Text.h"

namespace f4w {
namespace {

struct ProcEntry {
  DWORD pid = 0;
  DWORD parent = 0;
  std::wstring name;
};

std::vector<ProcEntry> Snapshot() {
  std::vector<ProcEntry> out;
  HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (snap == INVALID_HANDLE_VALUE) return out;
  PROCESSENTRY32W pe{};
  pe.dwSize = sizeof(pe);
  if (Process32FirstW(snap, &pe)) {
    do {
      out.push_back({pe.th32ProcessID, pe.th32ParentProcessID, std::wstring(pe.szExeFile)});
    } while (Process32NextW(snap, &pe));
  }
  CloseHandle(snap);
  return out;
}

uint64_t FileTimeToU64(const FILETIME& ft) {
  return (static_cast<uint64_t>(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
}

}  // namespace

std::vector<f4::ProcSample> SampleProcessTree() {
  std::vector<f4::ProcSample> samples;
  const auto procs = Snapshot();
  if (procs.empty()) return samples;

  std::unordered_map<DWORD, std::vector<DWORD>> children;
  for (const auto& p : procs) children[p.parent].push_back(p.pid);

  std::vector<DWORD> queue{GetCurrentProcessId()};
  std::unordered_map<DWORD, bool> seen;

  while (!queue.empty()) {
    const DWORD pid = queue.back();
    queue.pop_back();
    if (seen[pid]) continue;
    seen[pid] = true;

    for (DWORD child : children[pid])
      if (!seen[child]) queue.push_back(child);

    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ, FALSE, pid);
    if (!h) continue;

    FILETIME created, exited, kernel, user;
    PROCESS_MEMORY_COUNTERS pmc{};
    const bool haveTimes = GetProcessTimes(h, &created, &exited, &kernel, &user) != FALSE;
    const bool haveMemory = K32GetProcessMemoryInfo(h, &pmc, sizeof(pmc)) != FALSE;
    if (haveTimes && haveMemory) {
      f4::ProcSample sample;
      sample.workingSetBytes = pmc.WorkingSetSize;
      sample.privateBytes = pmc.PagefileUsage;
      sample.cpuTime100ns = FileTimeToU64(kernel) + FileTimeToU64(user);
      samples.push_back(sample);
    }
    CloseHandle(h);
  }
  return samples;
}

std::wstring FindRunningGameExe(const std::vector<f4::GameRule>& rules) {
  if (rules.empty()) return {};
  const std::vector<std::wstring> names = ListProcessNames();
  for (const std::wstring& name : names) {
    if (f4::MatchProcess(rules, WideToUtf8(name))) return name;
  }
  return {};
}

std::vector<std::wstring> ListProcessNames() {
  std::vector<std::wstring> names;
  for (const auto& p : Snapshot()) names.push_back(p.name);
  return names;
}

}  // namespace f4w
