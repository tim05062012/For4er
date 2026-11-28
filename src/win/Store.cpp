#include "win/Store.h"

#include <windows.h>
#include <shellapi.h>

#include <cstdio>
#include <cstdlib>

namespace f4w {
namespace {

std::wstring EnvDir(const wchar_t* var, const wchar_t* fallbackSub) {
  wchar_t buf[MAX_PATH * 2]{};
  DWORD n = GetEnvironmentVariableW(var, buf, static_cast<DWORD>(std::size(buf)));
  if (n == 0 || n >= std::size(buf)) return {};
  std::wstring dir(buf, n);
  (void)fallbackSub;
  return dir;
}

}  // namespace

std::wstring ExeDir() {
  wchar_t buf[MAX_PATH * 2]{};
  DWORD n = GetModuleFileNameW(nullptr, buf, static_cast<DWORD>(std::size(buf)));
  std::wstring path(buf, n);
  size_t slash = path.find_last_of(L"\\/");
  return slash == std::wstring::npos ? path : path.substr(0, slash);
}

std::wstring AppDataDir() {
  std::wstring base = EnvDir(L"APPDATA", L"");
  if (base.empty()) base = L".";
  return base + L"\\For4er";
}

std::wstring LocalDataDir() {
  std::wstring base = EnvDir(L"LOCALAPPDATA", L"");
  if (base.empty()) base = L".";
  return base + L"\\For4er";
}

std::wstring UserDataDir() { return LocalDataDir() + L"\\WebView2"; }

bool EnsureDirectory(const std::wstring& path) {
  if (path.empty()) return false;
  if (CreateDirectoryW(path.c_str(), nullptr)) return true;
  return GetLastError() == ERROR_ALREADY_EXISTS;
}

bool FileExists(const std::wstring& path) {
  DWORD attrs = GetFileAttributesW(path.c_str());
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
  bool ok = content.empty() || fwrite(content.data(), 1, content.size(), f) == content.size();
  fclose(f);
  return ok;
}

bool OpenInShell(const std::wstring& path) {
  HINSTANCE r = ShellExecuteW(nullptr, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
  return reinterpret_cast<INT_PTR>(r) > 32;
}

}  // namespace f4w
