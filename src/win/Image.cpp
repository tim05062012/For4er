#include "win/Image.h"

#include <windows.h>

#include <propidl.h>

#include <gdiplus.h>

namespace f4w {
namespace {

ULONG_PTR g_token = 0;
bool g_ready = false;

bool EnsureGdiplus() {
  if (g_ready) return true;
  Gdiplus::GdiplusStartupInput input;
  if (Gdiplus::GdiplusStartup(&g_token, &input, nullptr) != Gdiplus::Ok) return false;
  g_ready = true;
  return true;
}

}  // namespace

HICON DecodePngToIcon(IStream* stream, int size) {
  if (!stream || size <= 0) return nullptr;
  if (!EnsureGdiplus()) return nullptr;

  Gdiplus::Bitmap source(stream, FALSE);
  if (source.GetLastStatus() != Gdiplus::Ok) return nullptr;

  Gdiplus::Bitmap scaled(size, size, PixelFormat32bppARGB);
  if (scaled.GetLastStatus() != Gdiplus::Ok) return nullptr;

  {
    Gdiplus::Graphics graphics(&scaled);
    graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
    graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    if (graphics.DrawImage(&source, 0, 0, size, size) != Gdiplus::Ok) return nullptr;
  }

  HICON icon = nullptr;
  if (scaled.GetHICON(&icon) != Gdiplus::Ok) return nullptr;
  return icon;
}

void ShutdownImageSupport() {
  if (!g_ready) return;
  Gdiplus::GdiplusShutdown(g_token);
  g_ready = false;
  g_token = 0;
}

}  // namespace f4w
