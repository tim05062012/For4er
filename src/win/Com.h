#pragma once
// Minimal COM helpers. MinGW ships no WRL, and WebView2 headers rely on __uuidof
// definitions that do not link there, so we keep our own reference counting and
// pass explicit IIDs from WebView2Iids.h.
#include <windows.h>

#include <functional>
#include <utility>

namespace f4w {

template <class T>
class ComPtr {
 public:
  ComPtr() = default;
  ComPtr(std::nullptr_t) {}
  explicit ComPtr(T* p) : p_(p) {}
  ComPtr(const ComPtr& other) : p_(other.p_) {
    if (p_) p_->AddRef();
  }
  ComPtr(ComPtr&& other) noexcept : p_(other.p_) { other.p_ = nullptr; }
  ~ComPtr() { Reset(); }

  ComPtr& operator=(const ComPtr& other) {
    if (this != &other) {
      if (other.p_) other.p_->AddRef();
      Reset();
      p_ = other.p_;
    }
    return *this;
  }
  ComPtr& operator=(ComPtr&& other) noexcept {
    if (this != &other) {
      Reset();
      p_ = other.p_;
      other.p_ = nullptr;
    }
    return *this;
  }
  ComPtr& operator=(T* p) {
    if (p != p_) {
      if (p) p->AddRef();
      Reset();
      p_ = p;
    }
    return *this;
  }

  void Reset() {
    if (p_) {
      p_->Release();
      p_ = nullptr;
    }
  }
  void Attach(T* p) {
    Reset();
    p_ = p;
  }
  T* Detach() {
    T* p = p_;
    p_ = nullptr;
    return p;
  }
  T* Get() const { return p_; }
  T* operator->() const { return p_; }
  T** GetAddressOf() {
    Reset();
    return &p_;
  }
  explicit operator bool() const { return p_ != nullptr; }

 private:
  T* p_ = nullptr;
};

namespace detail {

template <class IFace, class F, class Signature>
class HandlerImpl;

template <class IFace, class F, class... A>
class HandlerImpl<IFace, F, HRESULT (STDMETHODCALLTYPE IFace::*)(A...)> final : public IFace {
 public:
  HandlerImpl(const GUID& iid, F fn) : iid_(iid), fn_(std::move(fn)) {}
  ~HandlerImpl() = default;

  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
    if (!ppv) return E_POINTER;
    if (IsEqualGUID(riid, IID_IUnknown) || IsEqualGUID(riid, iid_)) {
      *ppv = static_cast<IFace*>(this);
      AddRef();
      return S_OK;
    }
    *ppv = nullptr;
    return E_NOINTERFACE;
  }
  ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&ref_); }
  ULONG STDMETHODCALLTYPE Release() override {
    const ULONG n = InterlockedDecrement(&ref_);
    if (n == 0) delete this;
    return n;
  }
  HRESULT STDMETHODCALLTYPE Invoke(A... args) override { return fn_(args...); }

 private:
  LONG ref_ = 1;
  GUID iid_{};
  std::function<HRESULT(A...)> fn_;
};

}  // namespace detail

template <class IFace, class F>
IFace* MakeHandler(const GUID& iid, F&& fn) {
  using Impl = detail::HandlerImpl<IFace, std::decay_t<F>, decltype(&IFace::Invoke)>;
  return new Impl(iid, std::forward<F>(fn));
}

// Adds an event handler and drops our reference; the event source keeps its own.

}  // namespace f4w
