#pragma once
#include <string>

namespace f4w {

std::wstring ExeDir();
std::wstring AppDataDir();     // %APPDATA%\For4er
std::wstring LocalDataDir();   // %LOCALAPPDATA%\For4er
std::wstring UserDataDir();    // WebView2 profile root

bool EnsureDirectory(const std::wstring& path);
bool FileExists(const std::wstring& path);
std::string ReadFileUtf8(const std::wstring& path, bool* ok = nullptr);
bool WriteFileUtf8(const std::wstring& path, const std::string& content);

bool OpenInShell(const std::wstring& path);

}  // namespace f4w
