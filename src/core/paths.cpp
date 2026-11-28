#include "core/paths.h"

namespace f4 {
namespace {

std::wstring Join(std::wstring_view a, std::wstring_view b) {
  std::wstring out(a);
  while (!out.empty() && (out.back() == L'\\' || out.back() == L'/')) out.pop_back();
  out.push_back(L'\\');
  out.append(b);
  return out;
}

}  // namespace

AppPaths ResolvePaths(std::wstring_view exeDir, std::wstring_view roamingAppData,
                      std::wstring_view localAppData, bool portable) {
  AppPaths paths;
  paths.portable = portable;

  if (portable) {
    paths.dataRoot = Join(exeDir, L"data");
    paths.config = Join(paths.dataRoot, L"for4er.ini");
    paths.session = Join(paths.dataRoot, L"session.ini");
    paths.userData = Join(paths.dataRoot, L"WebView2");
  } else {
    paths.dataRoot = Join(roamingAppData, L"For4er");
    paths.config = Join(paths.dataRoot, L"for4er.ini");
    const std::wstring local = Join(localAppData, L"For4er");
    paths.session = Join(local, L"session.ini");
    paths.userData = Join(local, L"WebView2");
  }
  paths.trace = Join(paths.dataRoot, L"trace.log");
  return paths;
}

}  // namespace f4
