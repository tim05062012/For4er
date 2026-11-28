#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/config.h"
#include "core/metrics.h"

namespace f4w {

// One sample per process in our tree (our process, renderers, GPU, utilities).
std::vector<f4::ProcSample> SampleProcessTree();

// Scans running processes for the first rule match. Game mode is tied to the game
// running, not to it having focus, so alt-tabbing does not toggle anything.
std::wstring FindRunningGameExe(const std::vector<f4::GameRule>& rules);

// All running process names, for diagnostics.
std::vector<std::wstring> ListProcessNames();

}  // namespace f4w
