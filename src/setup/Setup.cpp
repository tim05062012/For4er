// For4er setup: per-user install (no UAC), Start Menu/Desktop shortcuts, Add/Remove
// Programs entry, and a matching uninstaller. Silent mode exists so CI can round-trip it.
#include <windows.h>

#include <shellapi.h>
#include <shlobj.h>

#include <cwchar>
#include <string>
#include <vector>

#include "version.h"
#include "win/Resources.h"

namespace {

constexpr wchar_t kAppName[] = L"For4er";
constexpr wchar_t kUninstallKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\For4er";
constexpr int kIdApp = 201;
constexpr int kIdLoader = 202;

struct Options {
  bool silent = false;
  bool uninstall = false;
  bool noShortcuts = false;
  bool noRegistry = false;
  bool purge = false;
  bool desktopShortcut = false;
  std::wstring dir;
};

std::wstring Join(const std::wstring& a, const wchar_t* b) {
  std::wstring out = a;
  while (!out.empty() && (out.back() == L'\\' || out.back() == L'/')) out.pop_back();
  out.push_back(L'\\');
  out += b;
  return out;
}

// Silent installs have no UI; failures go to %TEMP%\For4erSetup.log.
void Log(const std::wstring& line) {
  wchar_t tmp[MAX_PATH]{};
  if (!GetTempPathW(MAX_PATH, tmp)) return;
  const std::wstring path = std::wstring(tmp) + L"For4erSetup.log";
  HANDLE file = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS,
                            FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE) return;
  std::string utf8;
  const int n = WideCharToMultiByte(CP_UTF8, 0, line.c_str(), static_cast<int>(line.size()),
                                    nullptr, 0, nullptr, nullptr);
  if (n > 0) {
    utf8.resize(static_cast<size_t>(n));
    WideCharToMultiByte(CP_UTF8, 0, line.c_str(), static_cast<int>(line.size()), utf8.data(), n,
                        nullptr, nullptr);
    utf8 += "\r\n";
    DWORD written = 0;
    WriteFile(file, utf8.data(), static_cast<DWORD>(utf8.size()), &written, nullptr);
  }
  CloseHandle(file);
}


std::wstring KnownFolder(REFKNOWNFOLDERID id) {
  PWSTR raw = nullptr;
  if (FAILED(SHGetKnownFolderPath(id, 0, nullptr, &raw)) || !raw) return {};
  std::wstring out(raw);
  CoTaskMemFree(raw);
  return out;
}

std::wstring DefaultInstallDir() {
  std::wstring local = KnownFolder(FOLDERID_LocalAppData);
  if (local.empty()) {
    wchar_t buf[MAX_PATH]{};
    const DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", buf, MAX_PATH);
    local = n ? std::wstring(buf, n) : L".";
  }
  return Join(Join(local, L"Programs"), kAppName);
}

std::wstring StartMenuShortcut() {
  const std::wstring programs = KnownFolder(FOLDERID_Programs);
  return programs.empty() ? std::wstring() : Join(programs, L"For4er.lnk");
}

std::wstring DesktopShortcut() {
  const std::wstring desktop = KnownFolder(FOLDERID_Desktop);
  return desktop.empty() ? std::wstring() : Join(desktop, L"For4er.lnk");
}

Options ParseArgs() {
  Options o;
  int argc = 0;
  LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
  if (!argv) return o;
  for (int i = 1; i < argc; ++i) {
    const std::wstring arg = argv[i];
    if (arg == L"--silent" || arg == L"-s") o.silent = true;
    else if (arg == L"--uninstall") o.uninstall = true;
    else if (arg == L"--no-shortcuts") o.noShortcuts = true;
    else if (arg == L"--no-registry") o.noRegistry = true;
    else if (arg == L"--purge") o.purge = true;
    else if (arg == L"--desktop-shortcut") o.desktopShortcut = true;
    else if (arg == L"--dir" && i + 1 < argc) o.dir = argv[++i];
  }
  LocalFree(argv);
  return o;
}

bool ExtractResource(HINSTANCE inst, int id, const std::wstring& path) {
  HRSRC res = FindResourceW(inst, MAKEINTRESOURCEW(id), RT_RCDATA);
  if (!res) return false;
  const DWORD size = SizeofResource(inst, res);
  HGLOBAL data = LoadResource(inst, res);
  if (!data || size == 0) return false;
  const void* bytes = LockResource(data);
  if (!bytes) return false;

  HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                            FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE) return false;
  DWORD written = 0;
  const BOOL ok = WriteFile(file, bytes, size, &written, nullptr);
  CloseHandle(file);
  return ok && written == size;
}

bool EnsureDir(const std::wstring& path) {
  if (path.empty()) return false;
  if (CreateDirectoryW(path.c_str(), nullptr)) return true;
  return GetLastError() == ERROR_ALREADY_EXISTS;
}

bool CreateShortcut(const std::wstring& lnk, const std::wstring& target, const std::wstring& workDir,
                    const std::wstring& description) {
  if (lnk.empty()) return false;
  IShellLinkW* link = nullptr;
  if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW,
                              reinterpret_cast<void**>(&link))) ||
      !link)
    return false;

  link->SetPath(target.c_str());
  link->SetWorkingDirectory(workDir.c_str());
  link->SetDescription(description.c_str());
  link->SetIconLocation(target.c_str(), 0);

  bool ok = false;
  IPersistFile* file = nullptr;
  if (SUCCEEDED(link->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&file))) && file) {
    ok = SUCCEEDED(file->Save(lnk.c_str(), TRUE));
    file->Release();
  }
  link->Release();
  return ok;
}

void DeleteShortcuts() {
  const std::wstring start = StartMenuShortcut();
  if (!start.empty()) DeleteFileW(start.c_str());
  const std::wstring desktop = DesktopShortcut();
  if (!desktop.empty()) DeleteFileW(desktop.c_str());
}

bool RegisterUninstall(const std::wstring& dir) {
  HKEY key = nullptr;
  if (RegCreateKeyExW(HKEY_CURRENT_USER, kUninstallKey, 0, nullptr, 0, KEY_WRITE, nullptr, &key,
                      nullptr) != ERROR_SUCCESS)
    return false;

  const std::wstring app = Join(dir, L"for4er.exe");
  const std::wstring setup = Join(dir, L"For4erSetup.exe");
  const std::wstring version = L"" FOR4ER_VERSION;
  const std::wstring uninstall = L"\"" + setup + L"\" --uninstall";
  const std::wstring quiet = uninstall + L" --silent";

  auto setString = [&](const wchar_t* name, const std::wstring& value) {
    RegSetValueExW(key, name, 0, REG_SZ, reinterpret_cast<const BYTE*>(value.c_str()),
                   static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t)));
  };
  setString(L"DisplayName", kAppName);
  setString(L"DisplayVersion", version);
  setString(L"Publisher", kAppName);
  setString(L"InstallLocation", dir);
  setString(L"DisplayIcon", app);
  setString(L"UninstallString", uninstall);
  setString(L"QuietUninstallString", quiet);

  DWORD one = 1;
  RegSetValueExW(key, L"NoModify", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&one), sizeof(one));
  RegSetValueExW(key, L"NoRepair", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&one), sizeof(one));

  WIN32_FILE_ATTRIBUTE_DATA fad{};
  DWORD sizeKb = 0;
  if (GetFileAttributesExW(app.c_str(), GetFileExInfoStandard, &fad))
    sizeKb = (fad.nFileSizeLow + 1023) / 1024;
  RegSetValueExW(key, L"EstimatedSize", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&sizeKb),
                 sizeof(sizeKb));

  RegCloseKey(key);
  return true;
}

std::wstring ReadInstallLocation() {
  wchar_t buf[MAX_PATH * 2]{};
  DWORD size = sizeof(buf);
  if (RegGetValueW(HKEY_CURRENT_USER, kUninstallKey, L"InstallLocation", RRF_RT_REG_SZ, nullptr, buf,
                   &size) == ERROR_SUCCESS)
    return buf;
  return {};
}

std::wstring TargetUninstallDir(const Options& o) {
  if (!o.dir.empty()) return o.dir;
  const std::wstring fromRegistry = ReadInstallLocation();
  return fromRegistry.empty() ? DefaultInstallDir() : fromRegistry;
}

void CloseRunningBrowser() {
  for (int i = 0; i < 20; ++i) {
    HWND hwnd = FindWindowW(L"For4erMainWindow", nullptr);
    if (!hwnd) return;
    PostMessageW(hwnd, WM_CLOSE, 0, 0);
    Sleep(150);
  }
}

bool RemoveTree(const std::wstring& dir) {
  if (dir.empty()) return true;
  std::wstring pattern = Join(dir, L"*");
  WIN32_FIND_DATAW data{};
  HANDLE find = FindFirstFileW(pattern.c_str(), &data);
  if (find != INVALID_HANDLE_VALUE) {
    do {
      if (wcscmp(data.cFileName, L".") == 0 || wcscmp(data.cFileName, L"..") == 0) continue;
      const std::wstring child = Join(dir, data.cFileName);
      if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) RemoveTree(child);
      else DeleteFileW(child.c_str());
    } while (FindNextFileW(find, &data));
    FindClose(find);
  }
  return RemoveDirectoryW(dir.c_str()) != FALSE;
}

std::wstring SelfPath() {
  wchar_t buf[MAX_PATH * 2]{};
  const DWORD n = GetModuleFileNameW(nullptr, buf, static_cast<DWORD>(std::size(buf)));
  return std::wstring(buf, n);
}

// For4er renders with the WebView2 runtime; older Windows 10 machines may not have it.
bool WebView2RuntimePresent() {
  static const struct {
    HKEY root;
    const wchar_t* key;
  } kLocations[] = {
      {HKEY_LOCAL_MACHINE,
       L"SOFTWARE\\WOW6432Node\\Microsoft\\EdgeUpdate\\Clients\\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}"},
      {HKEY_LOCAL_MACHINE,
       L"SOFTWARE\\Microsoft\\EdgeUpdate\\Clients\\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}"},
      {HKEY_CURRENT_USER,
       L"Software\\Microsoft\\EdgeUpdate\\Clients\\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}"},
  };
  for (const auto& location : kLocations) {
    wchar_t version[64]{};
    DWORD size = sizeof(version);
    if (RegGetValueW(location.root, location.key, L"pv", RRF_RT_REG_SZ, nullptr, version, &size) ==
            ERROR_SUCCESS &&
        version[0] != 0 && wcscmp(version, L"0.0.0.0") != 0)
      return true;
  }
  return false;
}

bool Install(const Options& o, std::wstring* status) {
  const std::wstring dir = o.dir.empty() ? DefaultInstallDir() : o.dir;
  Log(L"install start: dir=" + dir + L" shortcuts=" + (o.noShortcuts ? L"0" : L"1") +
      L" registry=" + (o.noRegistry ? L"0" : L"1"));
  if (!EnsureDir(dir)) {
    const DWORD err = GetLastError();
    Log(L"EnsureDir failed: " + std::to_wstring(err));
    *status = L"Cannot create " + dir;
    return false;
  }

  const std::wstring app = Join(dir, L"for4er.exe");
  const std::wstring loader = Join(dir, L"WebView2Loader.dll");
  HINSTANCE inst = GetModuleHandleW(nullptr);

  if (!ExtractResource(inst, kIdApp, app)) {
    Log(L"Extract app failed: " + std::to_wstring(GetLastError()));
    *status = L"Cannot write for4er.exe";
    return false;
  }
  if (!ExtractResource(inst, kIdLoader, loader)) {
    Log(L"Extract loader failed: " + std::to_wstring(GetLastError()));
    *status = L"Cannot write WebView2Loader.dll";
    return false;
  }

  const std::wstring setupCopy = Join(dir, L"For4erSetup.exe");
  const std::wstring self = SelfPath();
  if (lstrcmpiW(self.c_str(), setupCopy.c_str()) != 0) {
    if (!CopyFileW(self.c_str(), setupCopy.c_str(), FALSE) &&
        GetLastError() != ERROR_SHARING_VIOLATION) {
      *status = L"Cannot copy the uninstaller";
      return false;
    }
  }

  if (!o.noShortcuts) {
    CreateShortcut(StartMenuShortcut(), app, dir, L"For4er - browser for gamers");
    if (o.desktopShortcut) CreateShortcut(DesktopShortcut(), app, dir, L"For4er - browser for gamers");
  }
  if (!o.noRegistry) RegisterUninstall(dir);

  *status = L"Installed to " + dir;
  return true;
}

bool Uninstall(const Options& o, std::wstring* status) {
  std::wstring dir = o.dir;
  if (dir.empty()) dir = ReadInstallLocation();
  if (dir.empty()) dir = DefaultInstallDir();

  CloseRunningBrowser();
  if (!o.noShortcuts) DeleteShortcuts();
  if (!o.noRegistry)
    RegDeleteTreeW(HKEY_CURRENT_USER, kUninstallKey);

  const std::wstring self = SelfPath();
  const std::wstring setupInDir = Join(dir, L"For4erSetup.exe");
  const bool selfInsideDir = lstrcmpiW(self.c_str(), setupInDir.c_str()) == 0;

  DeleteFileW(Join(dir, L"for4er.exe").c_str());
  DeleteFileW(Join(dir, L"WebView2Loader.dll").c_str());
  DeleteFileW(Join(dir, L"README.md").c_str());
  if (!selfInsideDir) DeleteFileW(setupInDir.c_str());

  for (int attempt = 0; attempt < 10; ++attempt) {
    if (RemoveDirectoryW(dir.c_str())) break;
    Sleep(50);
  }

  if (o.purge) {
    const std::wstring roaming = KnownFolder(FOLDERID_RoamingAppData);
    const std::wstring local = KnownFolder(FOLDERID_LocalAppData);
    if (!roaming.empty()) RemoveTree(Join(roaming, L"For4er"));
    if (!local.empty()) RemoveTree(Join(local, L"For4er"));
  }

  if (selfInsideDir) MoveFileExW(self.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);

  *status = L"Removed For4er";
  return true;
}

// ---------------------------------------------------------------- GUI

enum : int {
  kCtlTitle = 1001,
  kCtlPath = 1002,
  kCtlDesktop = 1003,
  kCtlLaunch = 1004,
  kCtlInstall = 1005,
  kCtlClose = 1006,
  kCtlStatus = 1007,
  kCtlGetWebView2 = 1008,
};

struct UiState {
  Options options;
  std::wstring installDir;
  bool done = false;
};

UiState g_ui;

struct Ui {
  HWND hwnd = nullptr;
  HWND status = nullptr;
  HWND install = nullptr;
  HWND close = nullptr;
};

Ui g;

void RefreshStatus(const std::wstring& text) {
  if (g.status) SetWindowTextW(g.status, text.c_str());
}

void DoInstall(HWND hwnd) {
  const bool desktop = SendMessageW(GetDlgItem(hwnd, kCtlDesktop), BM_GETCHECK, 0, 0) == BST_CHECKED;
  const bool launch = SendMessageW(GetDlgItem(hwnd, kCtlLaunch), BM_GETCHECK, 0, 0) == BST_CHECKED;
  Options o = g_ui.options;
  o.desktopShortcut = desktop;

  EnableWindow(g.install, FALSE);
  RefreshStatus(L"Installing...");
  UpdateWindow(hwnd);

  std::wstring status;
  const bool ok = Install(o, &status);
  RefreshStatus(ok ? status : L"Failed: " + status);
  if (g.close) SetWindowTextW(g.close, L"Close");
  EnableWindow(g.close, TRUE);
  g_ui.done = true;

  if (ok && launch) {
    const std::wstring app = Join(g_ui.installDir, L"for4er.exe");
    ShellExecuteW(hwnd, L"open", app.c_str(), nullptr, g_ui.installDir.c_str(), SW_SHOWNORMAL);
  }
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  switch (msg) {
    case WM_CREATE: {
      HINSTANCE inst = reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(hwnd, GWLP_HINSTANCE));
      const std::wstring installDir = g_ui.installDir;

      CreateWindowExW(0, L"STATIC", L"For4er", WS_CHILD | WS_VISIBLE, 20, 16, 300, 28, hwnd,
                      reinterpret_cast<HMENU>(kCtlTitle), inst, nullptr);
      CreateWindowExW(0, L"STATIC", L"A browser for gamers. Installs for this user only - no admin rights.",
                      WS_CHILD | WS_VISIBLE, 20, 52, 470, 20, hwnd, nullptr, inst, nullptr);
      CreateWindowExW(0, L"STATIC", (L"Location: " + installDir).c_str(), WS_CHILD | WS_VISIBLE,
                      20, 80, 470, 34, hwnd, reinterpret_cast<HMENU>(kCtlPath), inst, nullptr);
      CreateWindowExW(0, L"BUTTON", L"Create a desktop shortcut", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                      20, 122, 300, 22, hwnd, reinterpret_cast<HMENU>(kCtlDesktop), inst, nullptr);
      CreateWindowExW(0, L"BUTTON", L"Launch For4er after installing",
                      WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, 20, 148, 300, 22, hwnd,
                      reinterpret_cast<HMENU>(kCtlLaunch), inst, nullptr);
      SendMessageW(GetDlgItem(hwnd, kCtlLaunch), BM_SETCHECK, BST_CHECKED, 0);

      g.install = CreateWindowExW(0, L"BUTTON", L"Install", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
                                  270, 196, 100, 32, hwnd, reinterpret_cast<HMENU>(kCtlInstall), inst,
                                  nullptr);
      g.close = CreateWindowExW(0, L"BUTTON", L"Cancel", WS_CHILD | WS_VISIBLE, 380, 196, 100, 32,
                                hwnd, reinterpret_cast<HMENU>(kCtlClose), inst, nullptr);
      g.status = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_ENDELLIPSIS, 20, 240,
                                 470, 24, hwnd, reinterpret_cast<HMENU>(kCtlStatus), inst, nullptr);

      if (!WebView2RuntimePresent()) {
        CreateWindowExW(0, L"BUTTON", L"Download WebView2", WS_CHILD | WS_VISIBLE, 20, 196, 150, 32,
                        hwnd, reinterpret_cast<HMENU>(kCtlGetWebView2), inst, nullptr);
        SetWindowTextW(g.status,
                       L"WebView2 Runtime not found - For4er needs it. Click Download WebView2.");
      }

      HFONT font = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
      HFONT title = CreateFontW(-22, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
      for (HWND child = GetWindow(hwnd, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT)) {
        SendMessageW(child, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
      }
      SendMessageW(GetDlgItem(hwnd, kCtlTitle), WM_SETFONT, reinterpret_cast<WPARAM>(title), TRUE);

      SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(title));
      return 0;
    }
    case WM_COMMAND: {
      const int id = LOWORD(wp);
      if (id == kCtlInstall && !g_ui.done) DoInstall(hwnd);
      else if (id == kCtlClose) DestroyWindow(hwnd);
      else if (id == kCtlGetWebView2)
        ShellExecuteW(hwnd, L"open", L"https://go.microsoft.com/fwlink/p/?LinkId=2124703", nullptr,
                      nullptr, SW_SHOWNORMAL);
      return 0;
    }
    case WM_CLOSE:
      DestroyWindow(hwnd);
      return 0;
    case WM_DESTROY: {
      HFONT title = reinterpret_cast<HFONT>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
      if (title) DeleteObject(title);
      PostQuitMessage(0);
      return 0;
    }
    default:
      break;
  }
  return DefWindowProcW(hwnd, msg, wp, lp);
}

int RunGui(HINSTANCE inst, const Options& o) {
  g_ui.options = o;
  g_ui.installDir = o.dir.empty() ? DefaultInstallDir() : o.dir;

  WNDCLASSEXW wc{};
  wc.cbSize = sizeof(wc);
  wc.lpfnWndProc = WndProc;
  wc.hInstance = inst;
  wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
  wc.lpszClassName = L"For4erSetupWindow";
  wc.hIcon = static_cast<HICON>(LoadImageW(inst, MAKEINTRESOURCEW(IDI_FOR4ER), IMAGE_ICON,
                                           GetSystemMetrics(SM_CXICON),
                                           GetSystemMetrics(SM_CYICON), 0));
  if (!RegisterClassExW(&wc)) return 1;

  RECT r{0, 0, 490, 280};
  AdjustWindowRectEx(&r, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, FALSE, 0);
  HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"For4er Setup",
                              WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, CW_USEDEFAULT, CW_USEDEFAULT,
                              r.right - r.left, r.bottom - r.top, nullptr, nullptr, inst, nullptr);
  if (!hwnd) return 1;
  ShowWindow(hwnd, SW_SHOW);
  UpdateWindow(hwnd);

  MSG msg{};
  while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
    if (!IsDialogMessageW(hwnd, &msg)) {
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }
  }
  return 0;
}

}  // namespace

int WINAPI WinMain(HINSTANCE inst, HINSTANCE, LPSTR, int) {
  CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

  const Options o = ParseArgs();

  if (o.uninstall) {
    Options opts = o;
    const std::wstring dir = TargetUninstallDir(o);
    opts.dir = dir;

    // An executable cannot delete the folder it runs from. Hand the job to a temp copy.
    const std::wstring self = SelfPath();
    const std::wstring setupInDir = Join(dir, L"For4erSetup.exe");
    if (lstrcmpiW(self.c_str(), setupInDir.c_str()) == 0) {
      wchar_t tmp[MAX_PATH]{};
      if (GetTempPathW(MAX_PATH, tmp)) {
        const std::wstring tempSetup = std::wstring(tmp) + L"For4er-uninstall.exe";
        if (CopyFileW(self.c_str(), tempSetup.c_str(), FALSE)) {
          std::wstring args = L"--uninstall --dir \"" + dir + L"\"";
          if (opts.silent) args += L" --silent";
          if (opts.noShortcuts) args += L" --no-shortcuts";
          if (opts.noRegistry) args += L" --no-registry";
          if (opts.purge) args += L" --purge";
          ShellExecuteW(nullptr, L"open", tempSetup.c_str(), args.c_str(), nullptr, SW_SHOWNORMAL);
          CoUninitialize();
          return 0;
        }
      }
    }

    std::wstring status;
    const bool ok = Uninstall(opts, &status);
    if (!o.silent)
      MessageBoxW(nullptr, status.c_str(), L"For4er Setup",
                  ok ? MB_ICONINFORMATION : MB_ICONERROR);
    CoUninitialize();
    return ok ? 0 : 1;
  }

  if (o.silent) {
    if (!WebView2RuntimePresent()) Log(L"warning: WebView2 runtime not found");
    std::wstring status;
    const bool ok = Install(o, &status);
    CoUninitialize();
    return ok ? 0 : 1;
  }

  const int rc = RunGui(inst, o);
  CoUninitialize();
  return rc;
}
