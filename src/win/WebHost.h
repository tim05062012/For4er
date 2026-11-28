#pragma once
#include <windows.h>

#include <WebView2.h>

#include <string>

namespace f4w {

// Thin wrapper over WebView2Loader.dll. Loaded at runtime so the build has no
// import library dependency and a missing runtime produces a clear message.
class WebView2Api {
 public:
  ~WebView2Api();

  bool Load(std::wstring* error);
  bool loaded() const { return createEnv_ != nullptr; }

  HRESULT CreateEnvironment(const std::wstring& userDataDir,
                            ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler* handler);

  // e.g. "158.0.4370.45"; cached after first call.
  std::wstring RuntimeVersion();

 private:
  using CreateEnvFn = HRESULT(STDMETHODCALLTYPE*)(PCWSTR, PCWSTR, ICoreWebView2EnvironmentOptions*,
                                                  ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler*);
  using GetVersionFn = HRESULT(STDMETHODCALLTYPE*)(PCWSTR, LPWSTR*);

  HMODULE module_ = nullptr;
  CreateEnvFn createEnv_ = nullptr;
  GetVersionFn getVersion_ = nullptr;
  std::wstring version_;
};

}  // namespace f4w
