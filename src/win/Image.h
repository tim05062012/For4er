#pragma once
// Favicon decoding. WebView2 can hand us the icon as PNG; GDI+ turns that into an HICON
// at the size the tab strip needs.
#include <windows.h>

struct IStream;

namespace f4w {

HICON DecodePngToIcon(IStream* stream, int size);
void ShutdownImageSupport();

}  // namespace f4w
