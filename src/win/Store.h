#pragma once
#include <cstdint>
#include <string>

#include "core/paths.h"

namespace f4w {

std::wstring ExeDir();
std::wstring TempDir();

uint64_t NowUnixMs();

// Resolves config/session/profile locations. Portable mode is on when a
// `for4er.portable` marker sits next to the executable, or when overrideRoot is given
// (used by the selftest to keep its state out of the real profile).
void InitPaths(const std::wstring& overrideRoot = L"");
const f4::AppPaths& Paths();

bool EnsureDirectory(const std::wstring& path);
bool FileExists(const std::wstring& path);
std::string ReadFileUtf8(const std::wstring& path, bool* ok = nullptr);
bool WriteFileUtf8(const std::wstring& path, const std::string& content);

bool OpenInShell(const std::wstring& path);

}  // namespace f4w
