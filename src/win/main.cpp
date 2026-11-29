#include <windows.h>

#include <commctrl.h>
#include <shellapi.h>

#include <string>
#include <vector>

#include "core/config.h"
#include "version.h"
#include "win/MainWindow.h"
#include "win/Image.h"
#include "win/Store.h"
#include "win/Text.h"
#include "win/Update.h"

namespace {

void PrintToConsole(const std::wstring& text) {
  const std::string utf8 = f4w::WideToUtf8(text + L"\r\n");
  DWORD written = 0;

  // Honour shell redirection first: a GUI-subsystem process can still inherit stdout.
  HANDLE inherited = GetStdHandle(STD_OUTPUT_HANDLE);
  if (inherited && inherited != INVALID_HANDLE_VALUE) {
    const DWORD type = GetFileType(inherited);
    if (type == FILE_TYPE_DISK || type == FILE_TYPE_PIPE) {
      WriteFile(inherited, utf8.data(), static_cast<DWORD>(utf8.size()), &written, nullptr);
      return;
    }
  }

  if (!AttachConsole(ATTACH_PARENT_PROCESS)) return;
  HANDLE out = CreateFileW(L"CONOUT$", GENERIC_WRITE, FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0,
                           nullptr);
  if (out != INVALID_HANDLE_VALUE) {
    WriteFile(out, utf8.data(), static_cast<DWORD>(utf8.size()), &written, nullptr);
    CloseHandle(out);
  }
  FreeConsole();
}

void EnableDpiAwareness() {
  using Fn = BOOL(WINAPI*)(DPI_AWARENESS_CONTEXT);
  auto fn = reinterpret_cast<Fn>(
      GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDpiAwarenessContext"));
  if (fn) fn(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
}

}  // namespace

int WINAPI WinMain(HINSTANCE hinst, HINSTANCE, LPSTR, int) {
  EnableDpiAwareness();

  int argc = 0;
  LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
  bool selftest = false;
  bool showPaths = false;
  bool checkUpdates = false;
  std::wstring selftestPath = L"selftest.json";
  std::wstring initialUrl;
  for (int i = 1; i < argc; ++i) {
    const std::wstring arg = argv[i];
    if (arg == L"--selftest") {
      selftest = true;
      if (i + 1 < argc) selftestPath = argv[i + 1];
    } else if (arg == L"--paths") {
      showPaths = true;
    } else if (arg == L"--check-updates") {
      checkUpdates = true;
    } else if (arg == L"--open") {
      if (i + 1 < argc) initialUrl = argv[++i];
    } else if (arg == L"--version") {
      PrintToConsole(std::wstring(L"For4er ") + f4w::Utf8ToWide(FOR4ER_VERSION));
      if (argv) LocalFree(argv);
      return 0;
    } else if (arg == L"--help") {
      PrintToConsole(L"For4er " + f4w::Utf8ToWide(FOR4ER_VERSION) +
                     L"\n  for4er.exe                 launch\n"
                     L"  for4er.exe --selftest out  headless verification, writes JSON\n"
                     L"  for4er.exe --open <url>    open a URL\n"
                     L"  for4er.exe --paths         show storage locations (portable vs installed)\n"
                     L"  for4er.exe --check-updates query the latest GitHub release\n"
                     L"  for4er.exe --version       print version");
      if (argv) LocalFree(argv);
      return 0;
    }
  }
  if (argv) LocalFree(argv);

  HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  if (FAILED(com)) {
    MessageBoxW(nullptr, L"COM could not be initialised.", L"For4er", MB_ICONERROR);
    return 1;
  }
  INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_STANDARD_CLASSES};
  InitCommonControlsEx(&icc);

  if (selftest) {
    // Keep test state out of the real profile (and out of a portable install).
    f4w::InitPaths(f4w::TempDir() + L"\\For4er-selftest");
  } else {
    f4w::InitPaths();
  }

  const f4::AppPaths& paths = f4w::Paths();
  f4w::EnsureDirectory(paths.dataRoot);

  if (showPaths) {
    PrintToConsole(std::wstring(L"mode=") + (paths.portable ? L"portable" : L"installed") +
                   L"\ndata=" + paths.dataRoot + L"\nconfig=" + paths.config +
                   L"\nsession=" + paths.session + L"\nuserData=" + paths.userData);
    CoUninitialize();
    return 0;
  }

  if (checkUpdates) {
    const f4w::UpdateInfo info = f4w::CheckLatestRelease(f4w::Utf8ToWide(FOR4ER_VERSION));
    if (!info.ok) {
      PrintToConsole(L"update check failed: " + info.error);
      CoUninitialize();
      return 2;
    }
    PrintToConsole(L"current=v" + f4w::Utf8ToWide(FOR4ER_VERSION) + L"\nlatest=" + info.latest +
                   L"\navailable=" + (info.newer ? L"1" : L"0") + L"\nurl=" + info.url);
    CoUninitialize();
    return 0;
  }

  std::wstring configPath = paths.config;
  std::wstring sessionPath = paths.session;
  if (selftest) {
    // Start from defaults so the settings round-trip check is meaningful.
    DeleteFileW(configPath.c_str());
    DeleteFileW(sessionPath.c_str());
  }

  if (!f4w::FileExists(configPath)) f4w::WriteFileUtf8(configPath, f4::Config::Defaults().Serialize());

  bool readOk = false;
  const std::string text = f4w::ReadFileUtf8(configPath, &readOk);
  f4::Config cfg =
      (readOk && !text.empty()) ? f4::Config::Parse(text) : f4::Config::Defaults();

  if (!selftest) {
    HANDLE mutex = CreateMutexW(nullptr, FALSE, L"Local\\For4er.SingleInstance");
    if (mutex && GetLastError() == ERROR_ALREADY_EXISTS) {
      if (HWND existing = FindWindowW(L"For4erMainWindow", nullptr)) {
        ShowWindow(existing, SW_RESTORE);
        SetForegroundWindow(existing);
      }
      CoUninitialize();
      return 0;
    }
  }

  auto* window = f4w::MainWindow::Create(hinst, std::move(cfg), configPath, sessionPath);
  if (!window) {
    MessageBoxW(nullptr, L"For4er could not create its window.", L"For4er", MB_ICONERROR);
    CoUninitialize();
    return 1;
  }

  window->Show(SW_SHOW);
  if (selftest) window->StartSelftest(selftestPath);
  else if (!initialUrl.empty()) window->OpenUrl(initialUrl);

  MSG msg{};
  while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }

  const bool selftestOk = window->SelftestSucceeded();
  delete window;
  f4w::ShutdownImageSupport();
  CoUninitialize();
  return selftest ? (selftestOk ? 0 : 3) : 0;
}
