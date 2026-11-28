#include "win/Power.h"

#include <windows.h>

namespace f4w {
namespace {
bool g_eco = false;

struct PowerThrottlingState {
  ULONG Version;
  ULONG ControlMask;
  ULONG StateMask;
};
constexpr ULONG kPowerThrottlingCurrentVersion = 1;
constexpr ULONG kExecutionSpeed = 0x1;
}  // namespace

void SetEcoMode(bool on) {
  g_eco = on;
  SetPriorityClass(GetCurrentProcess(), on ? BELOW_NORMAL_PRIORITY_CLASS : NORMAL_PRIORITY_CLASS);

  // EcoQoS: the CPU prefers efficiency cores / low clocks for our processes.
  // Best effort; older Windows builds simply ignore it.
  PowerThrottlingState state{kPowerThrottlingCurrentVersion, kExecutionSpeed, on ? kExecutionSpeed : 0};
  auto setInfo = reinterpret_cast<BOOL(WINAPI*)(HANDLE, int, LPVOID, DWORD)>(
      GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "SetProcessInformation"));
  if (setInfo) setInfo(GetCurrentProcess(), 4 /* ProcessPowerThrottling */, &state, sizeof(state));
}

bool IsEcoMode() { return g_eco; }

}  // namespace f4w
