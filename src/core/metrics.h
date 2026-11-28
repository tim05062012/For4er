#pragma once
// Process accounting. The shell feeds raw OS counters in; all arithmetic lives here
// so the HUD numbers are testable and there is exactly one definition of "usage".
#include <cstdint>
#include <vector>

namespace f4 {

struct ProcSample {
  uint64_t workingSetBytes = 0;
  uint64_t privateBytes = 0;
  uint64_t cpuTime100ns = 0;  // cumulative, kernel + user
};

struct SystemSample {
  uint64_t workingSetBytes = 0;
  uint64_t privateBytes = 0;
  double cpuPercent = 0.0;  // percent of one core, summed over the process tree
  int processCount = 0;
};

// prevCpu100ns is the summed cumulative CPU of the previous sample, elapsed100ns the wall
// time between samples. CPU is derived from the delta so the number reflects "now".
SystemSample Aggregate(const std::vector<ProcSample>& procs, uint64_t prevCpu100ns,
                       uint64_t elapsed100ns);

struct Savings {
  uint64_t beforeBytes = 0;
  uint64_t afterBytes = 0;
  int suspendedTabs = 0;
};

uint64_t FreedBytes(const Savings& s);
double FreedPercent(const Savings& s);

}  // namespace f4
