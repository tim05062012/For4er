#include "core/metrics.h"

namespace f4 {

SystemSample Aggregate(const std::vector<ProcSample>& procs, uint64_t prevCpu100ns,
                       uint64_t elapsed100ns) {
  SystemSample out;
  uint64_t cpu = 0;
  for (const ProcSample& p : procs) {
    out.workingSetBytes += p.workingSetBytes;
    out.privateBytes += p.privateBytes;
    cpu += p.cpuTime100ns;
  }
  out.processCount = static_cast<int>(procs.size());
  if (elapsed100ns > 0 && cpu > prevCpu100ns) {
    out.cpuPercent =
        static_cast<double>(cpu - prevCpu100ns) / static_cast<double>(elapsed100ns) * 100.0;
  }
  return out;
}

uint64_t FreedBytes(const Savings& s) {
  return s.afterBytes >= s.beforeBytes ? 0 : s.beforeBytes - s.afterBytes;
}

double FreedPercent(const Savings& s) {
  if (s.beforeBytes == 0) return 0.0;
  return static_cast<double>(FreedBytes(s)) / static_cast<double>(s.beforeBytes) * 100.0;
}

}  // namespace f4
