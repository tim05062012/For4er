#include <algorithm>
#include <cstdio>

#include "core/extension.h"
#include "core/tsv.h"
#include "core/url.h"
#include "win/MainWindow.h"
#include "win/Store.h"
#include "win/Text.h"
#include "win/WebView2Iids.h"

namespace f4w {
namespace {

std::wstring RegistryPath() { return Paths().dataRoot + L"\\extensions.tsv"; }

bool CopyTree(const std::wstring& source, const std::wstring& destination) {
  if (!EnsureDirectory(destination)) return false;
  const std::wstring pattern = source + L"\\*";
  WIN32_FIND_DATAW data{};
  HANDLE find = FindFirstFileW(pattern.c_str(), &data);
  if (find == INVALID_HANDLE_VALUE) return false;
  bool ok = true;
  do {
    const std::wstring name = data.cFileName;
    if (name == L"." || name == L"..") continue;
    const std::wstring from = source + L"\\" + name;
    const std::wstring to = destination + L"\\" + name;
    if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
      ok = CopyTree(from, to) && ok;
    } else {
      ok = (CopyFileW(from.c_str(), to.c_str(), FALSE) != 0) && ok;
    }
  } while (FindNextFileW(find, &data));
  FindClose(find);
  return ok;
}

void RemoveTree(const std::wstring& path) {
  WIN32_FIND_DATAW data{};
  HANDLE find = FindFirstFileW((path + L"\\*").c_str(), &data);
  if (find != INVALID_HANDLE_VALUE) {
    do {
      const std::wstring name = data.cFileName;
      if (name == L"." || name == L"..") continue;
      const std::wstring child = path + L"\\" + name;
      if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) RemoveTree(child);
      else DeleteFileW(child.c_str());
    } while (FindNextFileW(find, &data));
    FindClose(find);
  }
  RemoveDirectoryW(path.c_str());
}

std::wstring ErrorText(HRESULT hr) {
  wchar_t buffer[64];
  swprintf(buffer, 64, L"0x%08lX", static_cast<unsigned long>(hr));
  return buffer;
}

}  // namespace

std::wstring MainWindow::ExtensionsDir() {
  const std::wstring dir = Paths().dataRoot + L"\\extensions";
  EnsureDirectory(dir);
  return dir;
}

void MainWindow::LoadExtensions() {
  extensions_.clear();
  bool ok = false;
  const std::string text = ReadFileUtf8(RegistryPath(), &ok);
  if (!ok) return;

  size_t pos = 0;
  while (pos < text.size()) {
    const size_t nl = text.find('\n', pos);
    std::string line = text.substr(pos, (nl == std::string::npos ? text.size() : nl) - pos);
    pos = (nl == std::string::npos) ? text.size() : nl + 1;
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line.empty() || line.front() == '#') continue;

    std::string fields[6];
    size_t start = 0;
    int count = 0;
    for (int i = 0; i < 5; ++i) {
      const size_t tab = line.find('\t', start);
      if (tab == std::string::npos) break;
      fields[count++] = line.substr(start, tab - start);
      start = tab + 1;
    }
    if (count != 5) continue;
    fields[5] = line.substr(start);

    InstalledExtension ext;
    ext.folder = f4::UnescapeTsvField(fields[0]);
    ext.id = f4::UnescapeTsvField(fields[1]);
    ext.name = f4::UnescapeTsvField(fields[2]);
    ext.version = f4::UnescapeTsvField(fields[3]);
    ext.enabled = fields[4] == "1";
    ext.permissions = f4::UnescapeTsvField(fields[5]);
    if (ext.folder.empty()) continue;
    extensions_.push_back(std::move(ext));
  }
}

void MainWindow::SaveExtensions() {
  std::string out;
  for (const InstalledExtension& ext : extensions_) {
    out += f4::EscapeTsvField(ext.folder);
    out.push_back('\t');
    out += f4::EscapeTsvField(ext.id);
    out.push_back('\t');
    out += f4::EscapeTsvField(ext.name);
    out.push_back('\t');
    out += f4::EscapeTsvField(ext.version);
    out.push_back('\t');
    out += ext.enabled ? "1" : "0";
    out.push_back('\t');
    out += f4::EscapeTsvField(ext.permissions);
    out.push_back('\n');
  }
  WriteFileUtf8(RegistryPath(), out);
}

ComPtr<ICoreWebView2Profile7> MainWindow::ExtensionsProfile() {
  ComPtr<ICoreWebView2Profile7> result;
  Tab* tab = ActiveTab();
  if (!tab || !tab->webview) return result;

  ComPtr<ICoreWebView2_13> webview13;
  if (FAILED(tab->webview->QueryInterface(iid::ICoreWebView2_13,
                                          reinterpret_cast<void**>(webview13.GetAddressOf()))) ||
      !webview13)
    return result;

  ComPtr<ICoreWebView2Profile> profile;
  if (FAILED(webview13->get_Profile(profile.GetAddressOf())) || !profile) return result;

  profile->QueryInterface(iid::ICoreWebView2Profile7,
                          reinterpret_cast<void**>(result.GetAddressOf()));
  return result;
}

bool MainWindow::ExtensionsSupported() {
  if (!extensionsSupportChecked_) {
    extensionsSupportChecked_ = true;
    const ComPtr<ICoreWebView2Profile7> profile = ExtensionsProfile();
    extensionsSupported_ = static_cast<bool>(profile);
  }
  return extensionsSupported_;
}

void MainWindow::InstallExtension(const std::wstring& sourceDir) {
  if (sourceDir.empty()) return;

  bool ok = false;
  const std::string json = ReadFileUtf8(sourceDir + L"\\manifest.json", &ok);
  if (!ok) {
    SetToast(L"manifest.json not found in that folder", 3500);
    return;
  }

  f4::ExtensionManifest manifest;
  std::string error;
  if (!f4::ParseExtensionManifest(json, &manifest, &error)) {
    SetToast(L"Invalid extension: " + Utf8ToWide(error), 4000);
    return;
  }

  const std::string folder = f4::ExtensionFolderName(WideToUtf8(sourceDir), manifest.name);
  const std::wstring destination = ExtensionsDir() + L"\\" + Utf8ToWide(folder);
  RemoveTree(destination);
  if (!CopyTree(sourceDir, destination)) {
    SetToast(L"Could not copy the extension files", 3500);
    return;
  }

  extensions_.erase(std::remove_if(extensions_.begin(), extensions_.end(),
                                   [&](const InstalledExtension& e) { return e.folder == folder; }),
                    extensions_.end());

  InstalledExtension ext;
  ext.folder = folder;
  ext.name = manifest.name;
  ext.version = manifest.version;
  ext.enabled = true;
  ext.permissions = f4::ExtensionPermissionSummary(manifest);
  extensions_.push_back(ext);
  SaveExtensions();

  AddExtensionToProfile(extensions_.size() - 1);
}

void MainWindow::AddExtensionToProfile(size_t index) {
  if (index >= extensions_.size()) return;
  ComPtr<ICoreWebView2Profile7> profile = ExtensionsProfile();
  if (!profile) {
    SetToast(L"This WebView2 runtime does not support extensions", 3500);
    return;
  }

  const std::string folder = extensions_[index].folder;
  const std::wstring path = ExtensionsDir() + L"\\" + Utf8ToWide(folder);

  auto* handler = MakeHandler<ICoreWebView2ProfileAddBrowserExtensionCompletedHandler>(
      iid::ICoreWebView2ProfileAddBrowserExtensionCompletedHandler,
      [this, folder](HRESULT hr, ICoreWebView2BrowserExtension* extension) -> HRESULT {
        if (FAILED(hr) || !extension) {
          SetToast(L"Extension install failed (" + ErrorText(hr) + L")", 4000);
          return S_OK;
        }
        LPWSTR id = nullptr;
        if (SUCCEEDED(extension->get_Id(&id)) && id) {
          for (InstalledExtension& ext : extensions_)
            if (ext.folder == folder) ext.id = WideToUtf8(id);
          CoTaskMemFree(id);
        }
        SaveExtensions();
        SetToast(L"Extension installed", 2000);
        RefreshExtensionsPage();
        return S_OK;
      });

  profile->AddBrowserExtension(path.c_str(), handler);
  handler->Release();
}

void MainWindow::SyncExtensions() {
  if (extensionsSynced_ || extensions_.empty()) return;
  ComPtr<ICoreWebView2Profile7> profile = ExtensionsProfile();
  if (!profile) return;
  extensionsSynced_ = true;

  auto* handler = MakeHandler<ICoreWebView2ProfileGetBrowserExtensionsCompletedHandler>(
      iid::ICoreWebView2ProfileGetBrowserExtensionsCompletedHandler,
      [this](HRESULT hr, ICoreWebView2BrowserExtensionList* list) -> HRESULT {
        std::vector<std::string> installed;
        if (SUCCEEDED(hr) && list) {
          UINT count = 0;
          if (SUCCEEDED(list->get_Count(&count))) {
            for (UINT i = 0; i < count; ++i) {
              ComPtr<ICoreWebView2BrowserExtension> extension;
              if (FAILED(list->GetValueAtIndex(i, extension.GetAddressOf())) || !extension) continue;
              LPWSTR id = nullptr;
              if (SUCCEEDED(extension->get_Id(&id)) && id) {
                installed.push_back(WideToUtf8(id));
                CoTaskMemFree(id);
              }
            }
          }
        }
        for (size_t i = 0; i < extensions_.size(); ++i) {
          const std::string& id = extensions_[i].id;
          if (id.empty() || std::find(installed.begin(), installed.end(), id) == installed.end())
            AddExtensionToProfile(i);
        }
        return S_OK;
      });
  profile->GetBrowserExtensions(handler);
  handler->Release();
}

void MainWindow::SetExtensionEnabled(const std::string& id, bool enabled) {
  ComPtr<ICoreWebView2Profile7> profile = ExtensionsProfile();
  if (!profile) return;

  auto* handler = MakeHandler<ICoreWebView2ProfileGetBrowserExtensionsCompletedHandler>(
      iid::ICoreWebView2ProfileGetBrowserExtensionsCompletedHandler,
      [this, id, enabled](HRESULT hr, ICoreWebView2BrowserExtensionList* list) -> HRESULT {
        if (FAILED(hr) || !list) return S_OK;
        UINT count = 0;
        if (FAILED(list->get_Count(&count))) return S_OK;
        for (UINT i = 0; i < count; ++i) {
          ComPtr<ICoreWebView2BrowserExtension> extension;
          if (FAILED(list->GetValueAtIndex(i, extension.GetAddressOf())) || !extension) continue;
          LPWSTR rawId = nullptr;
          if (FAILED(extension->get_Id(&rawId)) || !rawId) continue;
          const std::string current = WideToUtf8(rawId);
          CoTaskMemFree(rawId);
          if (current != id) continue;

          auto* done = MakeHandler<ICoreWebView2BrowserExtensionEnableCompletedHandler>(
              iid::ICoreWebView2BrowserExtensionEnableCompletedHandler,
              [this, id, enabled](HRESULT) -> HRESULT {
                for (InstalledExtension& ext : extensions_)
                  if (ext.id == id) ext.enabled = enabled;
                SaveExtensions();
                RefreshExtensionsPage();
                return S_OK;
              });
          extension->Enable(enabled ? TRUE : FALSE, done);
          done->Release();
          break;
        }
        return S_OK;
      });
  profile->GetBrowserExtensions(handler);
  handler->Release();
}

void MainWindow::RemoveExtension(const std::string& id) {
  // Remove the managed copy first so it is gone even if the profile call fails.
  const auto it = std::find_if(extensions_.begin(), extensions_.end(),
                               [&](const InstalledExtension& e) { return e.id == id; });
  if (it != extensions_.end()) {
    RemoveTree(ExtensionsDir() + L"\\" + Utf8ToWide(it->folder));
    extensions_.erase(it);
    SaveExtensions();
  }

  ComPtr<ICoreWebView2Profile7> profile = ExtensionsProfile();
  if (profile && !id.empty()) {
    auto* handler = MakeHandler<ICoreWebView2ProfileGetBrowserExtensionsCompletedHandler>(
        iid::ICoreWebView2ProfileGetBrowserExtensionsCompletedHandler,
        [this, id](HRESULT hr, ICoreWebView2BrowserExtensionList* list) -> HRESULT {
          if (FAILED(hr) || !list) return S_OK;
          UINT count = 0;
          if (FAILED(list->get_Count(&count))) return S_OK;
          for (UINT i = 0; i < count; ++i) {
            ComPtr<ICoreWebView2BrowserExtension> extension;
            if (FAILED(list->GetValueAtIndex(i, extension.GetAddressOf())) || !extension) continue;
            LPWSTR rawId = nullptr;
            if (FAILED(extension->get_Id(&rawId)) || !rawId) continue;
            const std::string current = WideToUtf8(rawId);
            CoTaskMemFree(rawId);
            if (current != id) continue;
            auto* done = MakeHandler<ICoreWebView2BrowserExtensionRemoveCompletedHandler>(
                iid::ICoreWebView2BrowserExtensionRemoveCompletedHandler,
                [this](HRESULT) -> HRESULT {
                  RefreshExtensionsPage();
                  return S_OK;
                });
            extension->Remove(done);
            done->Release();
            break;
          }
          return S_OK;
        });
    profile->GetBrowserExtensions(handler);
    handler->Release();
  }
  RefreshExtensionsPage();
}

void MainWindow::RefreshExtensionsPage() {
  if (Tab* tab = ActiveTab()) {
    if (f4::InternalPage(WideToUtf8(tab->url)) == "extensions") Navigate(*tab, tab->url);
  }
}

}  // namespace f4w
