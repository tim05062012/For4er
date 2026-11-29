#include "win/WebHost.h"

#include <objbase.h>

#include "win/Store.h"
#include "win/WebView2Iids.h"

namespace f4w {
namespace {

// Matches CORE_WEBVIEW_TARGET_PRODUCT_VERSION in WebView2EnvironmentOptions.h for the
// vendored SDK. An empty value here is rejected with E_INVALIDARG by the loader.
constexpr const wchar_t* kTargetVersion = L"158.0.4370.26";

// A browser that is not a billboard: no Edge sidebar, no shopping helpers, no first-run
// flows. These are the only extra switches we pass.
constexpr const wchar_t* kBrowserArgs =
    L"--disable-features=msEdgeSidebarV2,msWebOOUI,msPdfOOUI"
    L" --no-first-run --disable-sync";

class EnvOptions final : public ICoreWebView2EnvironmentOptions,
                         public ICoreWebView2EnvironmentOptions6 {
 public:
  explicit EnvOptions(std::wstring args) : args_(std::move(args)) {}
  ~EnvOptions() = default;

  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
    if (!ppv) return E_POINTER;
    if (IsEqualGUID(riid, IID_IUnknown) ||
        IsEqualGUID(riid, iid::ICoreWebView2EnvironmentOptions)) {
      *ppv = static_cast<ICoreWebView2EnvironmentOptions*>(this);
      AddRef();
      return S_OK;
    }
    if (IsEqualGUID(riid, iid::ICoreWebView2EnvironmentOptions6)) {
      *ppv = static_cast<ICoreWebView2EnvironmentOptions6*>(this);
      AddRef();
      return S_OK;
    }
    *ppv = nullptr;
    return E_NOINTERFACE;
  }
  ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&ref_); }
  ULONG STDMETHODCALLTYPE Release() override {
    const ULONG r = InterlockedDecrement(&ref_);
    if (r == 0) delete this;
    return r;
  }

  HRESULT STDMETHODCALLTYPE get_AdditionalBrowserArguments(LPWSTR* value) override {
    return Copy(value, args_);
  }
  HRESULT STDMETHODCALLTYPE put_AdditionalBrowserArguments(LPCWSTR value) override {
    args_ = value ? value : L"";
    return S_OK;
  }
  HRESULT STDMETHODCALLTYPE get_Language(LPWSTR* value) override { return Copy(value, L""); }
  HRESULT STDMETHODCALLTYPE put_Language(LPCWSTR) override { return S_OK; }
  HRESULT STDMETHODCALLTYPE get_TargetCompatibleBrowserVersion(LPWSTR* value) override {
    return Copy(value, kTargetVersion);
  }
  HRESULT STDMETHODCALLTYPE put_TargetCompatibleBrowserVersion(LPCWSTR) override { return S_OK; }
  HRESULT STDMETHODCALLTYPE get_AllowSingleSignOnUsingOSPrimaryAccount(BOOL* allow) override {
    if (!allow) return E_POINTER;
    *allow = FALSE;
    return S_OK;
  }
  HRESULT STDMETHODCALLTYPE put_AllowSingleSignOnUsingOSPrimaryAccount(BOOL) override {
    return S_OK;
  }

  HRESULT STDMETHODCALLTYPE get_AreBrowserExtensionsEnabled(BOOL* value) override {
    if (!value) return E_POINTER;
    *value = TRUE;
    return S_OK;
  }
  HRESULT STDMETHODCALLTYPE put_AreBrowserExtensionsEnabled(BOOL) override { return S_OK; }

 private:
  static HRESULT Copy(LPWSTR* out, const std::wstring& s) {
    if (!out) return E_POINTER;
    if (s.empty()) {  // unset, same as the SDK's behaviour
      *out = nullptr;
      return S_OK;
    }
    const size_t bytes = (s.size() + 1) * sizeof(wchar_t);
    auto* p = static_cast<LPWSTR>(CoTaskMemAlloc(bytes));
    if (!p) return E_OUTOFMEMORY;
    memcpy(p, s.c_str(), bytes);
    *out = p;
    return S_OK;
  }

  LONG ref_ = 1;
  std::wstring args_;
};

}  // namespace

WebView2Api::~WebView2Api() {
  if (module_) FreeLibrary(module_);
}

bool WebView2Api::Load(std::wstring* error) {
  if (createEnv_) return true;

  const std::wstring local = ExeDir() + L"\\WebView2Loader.dll";
  module_ = LoadLibraryW(local.c_str());
  if (!module_) module_ = LoadLibraryW(L"WebView2Loader.dll");
  if (!module_) {
    if (error) *error = L"WebView2Loader.dll not found next to for4er.exe";
    return false;
  }
  createEnv_ = reinterpret_cast<CreateEnvFn>(
      GetProcAddress(module_, "CreateCoreWebView2EnvironmentWithOptions"));
  getVersion_ = reinterpret_cast<GetVersionFn>(
      GetProcAddress(module_, "GetAvailableCoreWebView2BrowserVersionString"));
  if (!createEnv_) {
    if (error) *error = L"WebView2Loader.dll is missing the environment entry point";
    return false;
  }
  if (getVersion_) {
    LPWSTR v = nullptr;
    if (SUCCEEDED(getVersion_(nullptr, &v)) && v) {
      version_ = v;
      CoTaskMemFree(v);
    }
  }
  return true;
}

HRESULT WebView2Api::CreateEnvironment(
    const std::wstring& userDataDir,
    ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler* handler) {
  if (!createEnv_) return E_FAIL;
  EnsureDirectory(Paths().dataRoot);
  EnsureDirectory(userDataDir);
  auto* options = new EnvOptions(kBrowserArgs);
  const HRESULT hr = createEnv_(nullptr, userDataDir.c_str(), options, handler);
  options->Release();
  return hr;
}

std::wstring WebView2Api::RuntimeVersion() {
  return version_.empty() ? L"unknown" : version_;
}

}  // namespace f4w
