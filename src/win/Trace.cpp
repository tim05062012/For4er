#include "win/Trace.h"

#include <windows.h>

#include <cstdio>

#include "win/Store.h"
#include "win/Trace.h"

namespace f4w {

void Trace(const std::string& line) {
  SYSTEMTIME st{};
  GetLocalTime(&st);
  const std::wstring path = Paths().trace;
  FILE* f = _wfopen(path.c_str(), L"ab");
  if (!f) return;
  char stamp[64];
  std::snprintf(stamp, sizeof(stamp), "[%02d:%02d:%02d.%03d] ", st.wHour, st.wMinute, st.wSecond,
                st.wMilliseconds);
  std::string out = std::string(stamp) + line + "\n";
  fwrite(out.data(), 1, out.size(), f);
  fclose(f);
}

}  // namespace f4w
