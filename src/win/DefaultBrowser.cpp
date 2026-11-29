#include "win/DefaultBrowser.h"

#include <windows.h>
#include <shellapi.h>

namespace f4w {
namespace {

constexpr wchar_t kCapabilities[] = L"Software\\For4er\\Capabilities";
constexpr wchar_t kProgId[] = L"For4erHTML";

bool SetString(HKEY root, const wchar_t* subkey, const wchar_t* name, const std::wstring& value) {
  HKEY key = nullptr;
  if (RegCreateKeyExW(root, subkey, 0, nullptr, 0, KEY_WRITE, nullptr, &key, nullptr) !=
      ERROR_SUCCESS)
    return false;
  const LSTATUS status =
      RegSetValueExW(key, name, 0, REG_SZ, reinterpret_cast<const BYTE*>(value.c_str()),
                     static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t)));
  RegCloseKey(key);
  return status == ERROR_SUCCESS;
}

}  // namespace

bool RegisterBrowserCapabilities(const std::wstring& exePath) {
  if (exePath.empty()) return false;
  const std::wstring command = L"\"" + exePath + L"\" \"%1\"";

  bool ok = true;
  ok = SetString(HKEY_CURRENT_USER, kCapabilities, L"ApplicationName", L"For4er") && ok;
  ok = SetString(HKEY_CURRENT_USER, kCapabilities, L"ApplicationDescription",
                 L"Browser for gamers") &&
       ok;
  ok = SetString(HKEY_CURRENT_USER, kCapabilities, L"ApplicationIcon", exePath + L",0") && ok;

  const std::wstring associations = std::wstring(kCapabilities) + L"\\URLAssociations";
  ok = SetString(HKEY_CURRENT_USER, associations.c_str(), L"http", kProgId) && ok;
  ok = SetString(HKEY_CURRENT_USER, associations.c_str(), L"https", kProgId) && ok;

  const std::wstring openCommand =
      std::wstring(L"Software\\Classes\\") + kProgId + L"\\shell\\open\\command";
  ok = SetString(HKEY_CURRENT_USER, openCommand.c_str(), nullptr, command) && ok;
  const std::wstring iconKey = std::wstring(L"Software\\Classes\\") + kProgId + L"\\DefaultIcon";
  ok = SetString(HKEY_CURRENT_USER, iconKey.c_str(), nullptr, exePath + L",0") && ok;

  ok = SetString(HKEY_CURRENT_USER, L"Software\\RegisteredApplications", L"For4er",
                 L"Software\\For4er\\Capabilities") &&
       ok;
  return ok;
}

void OpenDefaultAppsSettings() {
  ShellExecuteW(nullptr, L"open", L"ms-settings:defaultapps", nullptr, nullptr, SW_SHOWNORMAL);
}

}  // namespace f4w
