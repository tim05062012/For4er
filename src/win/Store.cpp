#include "win/Store.h"

#include <windows.h>
#include <shellapi.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>

namespace f4w {
namespace {

std::wstring EnvDir(const wchar_t* var) {
  wchar_t buf[MAX_PATH * 2]{};
  const DWORD n = GetEnvironmentVariableW(var, buf, static_cast<DWORD>(std::size(buf)));
  if (n == 0 || n >= std::size(buf)) return L".";
  return std::wstring(buf, n);
}

f4::AppPaths g_paths;

}  // namespace

std::wstring ExeDir() {
  wchar_t buf[MAX_PATH * 2]{};
  const DWORD n = GetModuleFileNameW(nullptr, buf, static_cast<DWORD>(std::size(buf)));
  std::wstring path(buf, n);
  const size_t slash = path.find_last_of(L"\\/");
  return slash == std::wstring::npos ? path : path.substr(0, slash);
}

std::wstring TempDir() {
  wchar_t buf[MAX_PATH + 1]{};
  const DWORD n = GetTempPathW(static_cast<DWORD>(std::size(buf)), buf);
  std::wstring dir(buf, n);
  while (!dir.empty() && (dir.back() == L'\\' || dir.back() == L'/')) dir.pop_back();
  return dir.empty() ? L"." : dir;
}

void InitPaths(const std::wstring& overrideRoot) {
  const std::wstring exeDir = ExeDir();
  const bool portable =
      !overrideRoot.empty() || FileExists(exeDir + L"\\for4er.portable");
  const std::wstring root = overrideRoot.empty() ? exeDir : overrideRoot;
  g_paths = f4::ResolvePaths(root, EnvDir(L"APPDATA"), EnvDir(L"LOCALAPPDATA"), portable);
}

const f4::AppPaths& Paths() { return g_paths; }

uint64_t NowUnixMs() {
  using namespace std::chrono;
  return static_cast<uint64_t>(
      duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count());
}

bool EnsureDirectory(const std::wstring& path) {
  if (path.empty()) return false;
  if (CreateDirectoryW(path.c_str(), nullptr)) return true;
  return GetLastError() == ERROR_ALREADY_EXISTS;
}

bool FileExists(const std::wstring& path) {
  const DWORD attrs = GetFileAttributesW(path.c_str());
  return attrs != INVALID_FILE_ATTRIBUTES && !(attrs & FILE_ATTRIBUTE_DIRECTORY);
}

std::string ReadFileUtf8(const std::wstring& path, bool* ok) {
  if (ok) *ok = false;
  FILE* f = _wfopen(path.c_str(), L"rb");
  if (!f) return {};
  std::string out;
  char buf[8192];
  size_t n;
  while ((n = fread(buf, 1, sizeof(buf), f)) > 0) out.append(buf, n);
  fclose(f);
  if (ok) *ok = true;
  return out;
}

bool WriteFileUtf8(const std::wstring& path, const std::string& content) {
  FILE* f = _wfopen(path.c_str(), L"wb");
  if (!f) return false;
  const bool ok = content.empty() || fwrite(content.data(), 1, content.size(), f) == content.size();
  fclose(f);
  return ok;
}

bool OpenInShell(const std::wstring& path) {
  const HINSTANCE r = ShellExecuteW(nullptr, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
  return reinterpret_cast<INT_PTR>(r) > 32;
}

}  // namespace f4w
