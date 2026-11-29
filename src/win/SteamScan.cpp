#include "win/SteamScan.h"

#include <windows.h>

#include <algorithm>
#include <cwchar>
#include <string>
#include <vector>

#include "core/steam.h"
#include "core/url.h"
#include "win/Store.h"
#include "win/Text.h"

namespace f4w {
namespace {

std::wstring Join(const std::wstring& a, const wchar_t* b) {
  std::wstring out = a;
  while (!out.empty() && (out.back() == L'\\' || out.back() == L'/')) out.pop_back();
  out.push_back(L'\\');
  out += b;
  return out;
}

std::wstring SteamRoot() {
  wchar_t buf[MAX_PATH * 2]{};
  DWORD size = sizeof(buf);
  if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath", RRF_RT_REG_SZ,
                   nullptr, buf, &size) != ERROR_SUCCESS)
    return {};
  std::wstring path(buf);
  for (wchar_t& c : path)
    if (c == L'/') c = L'\\';
  return path;
}

void CollectExes(const std::wstring& dir, const std::wstring& relative, int depth,
                 std::vector<std::string>* out) {
  if (depth > 3 || out->size() >= 600) return;
  const std::wstring pattern = Join(dir, L"*");
  WIN32_FIND_DATAW data{};
  HANDLE find = FindFirstFileW(pattern.c_str(), &data);
  if (find == INVALID_HANDLE_VALUE) return;

  do {
    if (out->size() >= 600) break;
    const std::wstring name = data.cFileName;
    if (name == L"." || name == L"..") continue;
    const std::wstring child = Join(dir, name.c_str());
    const std::wstring childRel = relative.empty() ? name : relative + L"\\" + name;

    if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
      CollectExes(child, childRel, depth + 1, out);
      continue;
    }
    if (name.size() < 4) continue;
    std::wstring lower = name;
    for (wchar_t& c : lower) c = static_cast<wchar_t>(towlower(c));
    if (lower.size() >= 4 && lower.substr(lower.size() - 4) == L".exe")
      out->push_back(WideToUtf8(childRel));
  } while (FindNextFileW(find, &data));
  FindClose(find);
}

std::vector<std::wstring> Libraries(const std::wstring& steamRoot) {
  std::vector<std::wstring> libs{steamRoot};
  bool ok = false;
  const std::string vdf = ReadFileUtf8(Join(steamRoot, L"steamapps\\libraryfolders.vdf"), &ok);
  if (ok) {
    for (const std::string& path : f4::ParseSteamLibraryFolders(vdf)) {
      std::wstring wide = Utf8ToWide(path);
      if (!wide.empty()) libs.push_back(std::move(wide));
    }
  }
  return libs;
}

}  // namespace

std::vector<SteamSuggestion> ScanSteamLibrary() {
  std::vector<SteamSuggestion> out;
  const std::wstring root = SteamRoot();
  if (root.empty()) return out;

  std::vector<std::string> seen;
  for (const std::wstring& lib : Libraries(root)) {
    const std::wstring apps = Join(lib, L"steamapps");
    WIN32_FIND_DATAW data{};
    HANDLE find = FindFirstFileW(Join(apps, L"appmanifest_*.acf").c_str(), &data);
    if (find == INVALID_HANDLE_VALUE) continue;

    do {
      if (out.size() >= 80) break;
      bool ok = false;
      const std::string acf = ReadFileUtf8(Join(apps, data.cFileName), &ok);
      if (!ok) continue;

      f4::SteamAppManifest manifest;
      if (!f4::ParseSteamAppManifest(acf, &manifest)) continue;

      const std::wstring installDir =
          Join(Join(apps, L"common"), Utf8ToWide(manifest.installDir).c_str());
      if (GetFileAttributesW(installDir.c_str()) == INVALID_FILE_ATTRIBUTES) continue;

      std::vector<std::string> exes;
      CollectExes(installDir, L"", 0, &exes);
      if (exes.empty()) continue;

      const std::string best = f4::PickGameExecutable(manifest.name, exes);
      if (best.empty()) continue;

      std::string exe = best;
      const size_t slash = exe.find_last_of("\\/");
      if (slash != std::string::npos) exe = exe.substr(slash + 1);

      const std::string lowered = f4::ToLowerAscii(exe);
      if (std::find(seen.begin(), seen.end(), lowered) != seen.end()) continue;
      seen.push_back(lowered);
      out.push_back({exe, manifest.name});
    } while (FindNextFileW(find, &data));
    FindClose(find);
  }

  std::sort(out.begin(), out.end(),
            [](const SteamSuggestion& a, const SteamSuggestion& b) { return a.name < b.name; });
  return out;
}

}  // namespace f4w
