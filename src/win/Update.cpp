#include "win/Update.h"

#include <windows.h>
#include <winhttp.h>

#include <string>

#include "core/update.h"
#include "win/Text.h"

namespace f4w {
namespace {

std::string HttpGet(const wchar_t* host, const wchar_t* path, std::wstring* error) {
  std::string body;
  HINTERNET session = WinHttpOpen(L"For4er update check",
                                  WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME,
                                  WINHTTP_NO_PROXY_BYPASS, 0);
  if (!session) {
    if (error) *error = L"WinHTTP could not start";
    return body;
  }
  WinHttpSetTimeouts(session, 5000, 5000, 5000, 5000);

  HINTERNET connection = WinHttpConnect(session, host, INTERNET_DEFAULT_HTTPS_PORT, 0);
  if (!connection) {
    if (error) *error = L"Could not reach GitHub";
    WinHttpCloseHandle(session);
    return body;
  }

  HINTERNET request =
      WinHttpOpenRequest(connection, L"GET", path, nullptr, WINHTTP_NO_REFERER,
                         WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
  if (!request) {
    if (error) *error = L"Could not create the request";
    WinHttpCloseHandle(connection);
    WinHttpCloseHandle(session);
    return body;
  }

  const wchar_t* headers = L"User-Agent: For4er\r\nAccept: application/vnd.github+json\r\n";
  BOOL ok = WinHttpSendRequest(request, headers, static_cast<DWORD>(-1), WINHTTP_NO_REQUEST_DATA, 0,
                               0, 0);
  if (ok) ok = WinHttpReceiveResponse(request, nullptr);

  if (!ok) {
    if (error) *error = L"No response from GitHub";
    WinHttpCloseHandle(request);
    WinHttpCloseHandle(connection);
    WinHttpCloseHandle(session);
    return body;
  }

  DWORD available = 0;
  do {
    available = 0;
    if (!WinHttpQueryDataAvailable(request, &available) || available == 0) break;
    if (body.size() > 512 * 1024) break;
    std::string chunk(available, '\0');
    DWORD read = 0;
    if (!WinHttpReadData(request, chunk.data(), available, &read) || read == 0) break;
    chunk.resize(read);
    body += chunk;
  } while (available > 0);

  WinHttpCloseHandle(request);
  WinHttpCloseHandle(connection);
  WinHttpCloseHandle(session);
  return body;
}

}  // namespace

UpdateInfo CheckLatestRelease(const std::wstring& currentVersion) {
  UpdateInfo info;
  std::wstring error;
  const std::string body =
      HttpGet(L"api.github.com", L"/repos/tim05062012/For4er/releases/latest", &error);
  if (body.empty()) {
    info.error = error.empty() ? L"Empty response" : error;
    return info;
  }

  const std::string tag = f4::ExtractJsonString(body, "tag_name");
  const std::string page = f4::ExtractJsonString(body, "html_url");
  if (tag.empty()) {
    info.error = L"Unexpected release data";
    return info;
  }

  info.ok = true;
  info.latest = Utf8ToWide(tag);
  info.url = Utf8ToWide(page);
  info.newer = f4::IsNewerVersion(WideToUtf8(currentVersion), tag);
  if (info.url.empty()) info.url = L"https://github.com/tim05062012/For4er/releases";
  return info;
}

}  // namespace f4w
