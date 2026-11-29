#pragma once
// Address-bar grammar. Pure string logic so it can be unit tested without a browser.
#include <string>
#include <string_view>

namespace f4 {

enum class AddressKind { Url, Search, Internal };

struct AddressTarget {
  AddressKind kind = AddressKind::Search;
  std::string url;  // fully qualified URL to navigate to
};

std::string Trim(std::string_view s);
std::string ToLowerAscii(std::string_view s);

// True when `input` should be treated as a destination instead of a search query.
bool LooksLikeUrl(std::string_view input);

// Adds the scheme a browser would assume (https://, http:// for local hosts).
std::string NormalizeTypedUrl(std::string_view input);

std::string PercentEncodeQuery(std::string_view s);
std::string BuildSearchUrl(std::string_view searchTemplate, std::string_view query);

// for4er://newtab, for4er://settings, ... -> Internal.
bool IsInternalUrl(std::string_view url);
// "for4er://stats?x=1" -> "stats". Empty when not internal.
std::string InternalPage(std::string_view url);

// Lower-case host without scheme, userinfo, port or "www." prefix.
std::string HostOf(std::string_view url);

AddressTarget ResolveAddress(std::string_view input, std::string_view searchTemplate);

}  // namespace f4
