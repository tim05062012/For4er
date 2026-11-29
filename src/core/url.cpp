#include "core/url.h"

#include <algorithm>
#include <cctype>
#include <vector>

namespace f4 {
namespace {

bool IsAlpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
bool IsDigit(char c) { return c >= '0' && c <= '9'; }
bool IsAlnum(char c) { return IsAlpha(c) || IsDigit(c); }
bool IsSpace(char c) {
  return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
}
bool IsControl(char c) { return static_cast<unsigned char>(c) < 0x20 || c == 0x7f; }

std::string_view SchemeOf(std::string_view s) {
  if (s.empty() || !IsAlpha(s[0])) return {};
  size_t i = 1;
  while (i < s.size() && (IsAlnum(s[i]) || s[i] == '+' || s[i] == '-' || s[i] == '.')) ++i;
  if (i < s.size() && s[i] == ':') return s.substr(0, i);
  return {};
}

bool IsKnownScheme(std::string_view scheme) {
  static const char* kKnown[] = {"http",   "https", "file", "ftp",  "ftps", "mailto",
                                 "data",   "about", "blob", "view-source", "ws", "wss",
                                 "for4er", "edge"};
  for (const char* k : kKnown)
    if (scheme == k) return true;
  return false;
}

bool LooksLikeIpv4(std::string_view host) {
  int parts = 0;
  size_t i = 0;
  while (i < host.size()) {
    int value = 0;
    int digits = 0;
    while (i < host.size() && IsDigit(host[i])) {
      value = value * 10 + (host[i] - '0');
      ++i;
      ++digits;
      if (digits > 3) return false;
    }
    if (digits == 0 || value > 255) return false;
    ++parts;
    if (i == host.size()) break;
    if (host[i] != '.') return false;
    ++i;
    if (i == host.size()) return false;
  }
  return parts == 4;
}

std::string_view HostWithoutPort(std::string_view host) {
  if (!host.empty() && host.front() == '[') {
    size_t close = host.find(']');
    return close == std::string_view::npos ? host : host.substr(0, close + 1);
  }
  size_t colon = host.rfind(':');
  if (colon != std::string_view::npos) {
    std::string_view port = host.substr(colon + 1);
    if (!port.empty() && port.size() <= 5 && std::all_of(port.begin(), port.end(), IsDigit))
      return host.substr(0, colon);
  }
  return host;
}

bool IsLocalHost(std::string_view hostWithPort) {
  std::string_view host = HostWithoutPort(hostWithPort);
  return host == "localhost" || host == "127.0.0.1" || host == "0.0.0.0" || LooksLikeIpv4(host);
}

// Splits "example.com:8080/path" into host and the index where host ends.
std::string_view HostPart(std::string_view s, size_t* hostEnd) {
  size_t end = s.find_first_of("/?#");
  std::string_view head = s.substr(0, end == std::string_view::npos ? s.size() : end);
  if (hostEnd) *hostEnd = head.size();
  return head;
}

bool LooksLikeDomain(std::string_view hostWithPort) {
  if (hostWithPort.empty()) return false;
  std::string_view host = hostWithPort;
  size_t colon = host.rfind(':');
  if (colon != std::string_view::npos) {
    std::string_view port = host.substr(colon + 1);
    if (port.empty() || port.size() > 5) return false;
    for (char c : port)
      if (!IsDigit(c)) return false;
    host = host.substr(0, colon);
  }
  if (host.empty() || host.front() == '.' || host.back() == '.') return false;
  if (host.find('@') != std::string_view::npos) {
    host = host.substr(host.rfind('@') + 1);
    if (host.empty()) return false;
  }
  if (LooksLikeIpv4(host)) return true;

  size_t lastDot = host.rfind('.');
  if (lastDot == std::string_view::npos) return false;
  std::string_view tld = host.substr(lastDot + 1);
  if (tld.size() < 2) return false;
  for (char c : tld)
    if (!IsAlpha(c)) return false;

  for (char c : host) {
    if (!(IsAlnum(c) || c == '.' || c == '-' || c == '_')) return false;
  }
  return true;
}

}  // namespace

std::string Trim(std::string_view s) {
  size_t b = 0, e = s.size();
  while (b < e && IsSpace(s[b])) ++b;
  while (e > b && IsSpace(s[e - 1])) --e;
  return std::string(s.substr(b, e - b));
}

std::string ToLowerAscii(std::string_view s) {
  std::string out(s);
  for (char& c : out)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return out;
}

bool LooksLikeUrl(std::string_view raw) {
  std::string_view s = raw;
  size_t b = 0, e = s.size();
  while (b < e && IsSpace(s[b])) ++b;
  while (e > b && IsSpace(s[e - 1])) --e;
  s = s.substr(b, e - b);
  if (s.empty()) return false;

  for (char c : s)
    if (IsSpace(c) || IsControl(c)) return false;

  if (auto scheme = SchemeOf(s); !scheme.empty()) {
    if (IsKnownScheme(ToLowerAscii(scheme))) return true;
    // "localhost:8080" parses as scheme "localhost" but is a host.
    std::string_view rest = s.substr(scheme.size() + 1);
    if (!rest.empty() && std::all_of(rest.begin(), rest.end(), IsDigit)) return true;
    return false;
  }

  if (s.front() == '[') return true;  // [::1]
  if (s.front() == '/' || s.front() == '\\' || s.front() == '.') return false;

  size_t hostEnd = 0;
  std::string_view host = HostPart(s, &hostEnd);
  if (IsLocalHost(ToLowerAscii(host))) return true;
  return LooksLikeDomain(host);
}

std::string NormalizeTypedUrl(std::string_view raw) {
  std::string s = Trim(raw);
  if (s.empty()) return s;
  if (auto scheme = SchemeOf(s); !scheme.empty() && IsKnownScheme(ToLowerAscii(scheme))) return s;

  size_t hostEnd = 0;
  std::string_view host = HostPart(s, &hostEnd);
  std::string lower = ToLowerAscii(host);
  if (IsLocalHost(lower)) return "http://" + s;
  return "https://" + s;
}

std::string PercentEncodeQuery(std::string_view s) {
  static const char* kHex = "0123456789ABCDEF";
  std::string out;
  out.reserve(s.size());
  for (unsigned char c : s) {
    if (IsAlnum(static_cast<char>(c)) || c == '-' || c == '_' || c == '.' || c == '~') {
      out.push_back(static_cast<char>(c));
    } else {
      out.push_back('%');
      out.push_back(kHex[c >> 4]);
      out.push_back(kHex[c & 0xf]);
    }
  }
  return out;
}

std::string BuildSearchUrl(std::string_view searchTemplate, std::string_view query) {
  std::string encoded = PercentEncodeQuery(query);
  std::string tmpl(searchTemplate);
  size_t pos = tmpl.find("%s");
  if (pos == std::string::npos) return tmpl + encoded;
  tmpl.replace(pos, 2, encoded);
  return tmpl;
}

bool IsInternalUrl(std::string_view url) {
  return ToLowerAscii(url.substr(0, std::min<size_t>(url.size(), 9))) == "for4er://";
}

std::string InternalPage(std::string_view url) {
  if (!IsInternalUrl(url)) return {};
  size_t start = 9;
  size_t end = url.find_first_of("?#", start);
  std::string page(url.substr(start, (end == std::string_view::npos ? url.size() : end) - start));
  while (!page.empty() && page.back() == '/') page.pop_back();
  if (page.empty()) page = "newtab";
  return ToLowerAscii(page);
}

std::string HostOf(std::string_view url) {
  std::string_view s = url;
  const size_t scheme = s.find("://");
  if (scheme != std::string_view::npos) s.remove_prefix(scheme + 3);
  const size_t end = s.find_first_of("/?#");
  std::string_view host = s.substr(0, end == std::string_view::npos ? s.size() : end);
  const size_t at = host.rfind('@');
  if (at != std::string_view::npos) host.remove_prefix(at + 1);
  if (!host.empty() && host.front() == '[') {
    const size_t close = host.find(']');
    if (close != std::string_view::npos) host = host.substr(0, close + 1);
  } else {
    const size_t colon = host.rfind(':');
    if (colon != std::string_view::npos) host = host.substr(0, colon);
  }
  if (host.rfind("www.", 0) == 0 && host.size() > 4) host.remove_prefix(4);
  return ToLowerAscii(host);
}

AddressTarget ResolveAddress(std::string_view raw, std::string_view searchTemplate) {
  std::string input = Trim(raw);
  if (input.empty()) return {AddressKind::Internal, "for4er://newtab"};

  if (IsInternalUrl(input)) return {AddressKind::Internal, input};

  if (LooksLikeUrl(input))
    return {AddressKind::Url, NormalizeTypedUrl(input)};

  return {AddressKind::Search, BuildSearchUrl(searchTemplate, input)};
}

}  // namespace f4
