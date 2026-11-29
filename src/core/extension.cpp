#include "core/extension.h"

#include <algorithm>
#include <cctype>
#include <cstdio>

#include "core/json.h"

namespace f4 {
namespace {

void CollectStrings(const JsonValue* array, std::vector<std::string>* out) {
  if (!array || array->type != JsonValue::Type::Array) return;
  for (const JsonValue& item : array->arrayValue)
    if (item.type == JsonValue::Type::String && !item.stringValue.empty())
      out->push_back(item.stringValue);
}

std::string Sanitize(std::string_view text) {
  std::string out;
  out.reserve(text.size());
  bool dash = false;
  for (char c : text) {
    const unsigned char uc = static_cast<unsigned char>(c);
    if (std::isalnum(uc)) {
      out.push_back(static_cast<char>(std::tolower(uc)));
      dash = false;
    } else if (!out.empty() && !dash) {
      out.push_back('-');
      dash = true;
    }
    if (out.size() >= 32) break;
  }
  while (!out.empty() && out.back() == '-') out.pop_back();
  return out;
}

}  // namespace

bool ParseExtensionManifest(std::string_view json, ExtensionManifest* out, std::string* error) {
  if (!out) return false;
  JsonValue root;
  std::string parseError;
  if (!ParseJson(json, &root, &parseError)) {
    if (error) *error = "invalid JSON: " + parseError;
    return false;
  }
  if (root.type != JsonValue::Type::Object) {
    if (error) *error = "manifest is not an object";
    return false;
  }

  ExtensionManifest manifest;
  const JsonValue* version = root.Find("manifest_version");
  if (version && version->type == JsonValue::Type::Number)
    manifest.manifestVersion = static_cast<int>(version->numberValue);

  if (const std::string* name = root.GetString("name"))
    manifest.name = *name;
  if (const std::string* value = root.GetString("version"))
    manifest.version = *value;
  if (const std::string* description = root.GetString("description"))
    manifest.description = *description;

  CollectStrings(root.Find("permissions"), &manifest.permissions);
  CollectStrings(root.Find("host_permissions"), &manifest.hostPermissions);

  if (const JsonValue* scripts = root.Find("content_scripts");
      scripts && scripts->type == JsonValue::Type::Array) {
    for (const JsonValue& script : scripts->arrayValue) {
      if (script.type != JsonValue::Type::Object) continue;
      CollectStrings(script.Find("matches"), &manifest.matches);
    }
  }

  if (manifest.name.empty() || manifest.version.empty()) {
    if (error) *error = "manifest is missing name or version";
    return false;
  }
  if (manifest.manifestVersion != 3) {
    if (error) *error = "only manifest v3 extensions are supported";
    return false;
  }

  *out = std::move(manifest);
  return true;
}

std::string ExtensionFolderName(std::string_view sourcePath, std::string_view name) {
  const std::string base = Sanitize(name);
  uint32_t hash = 2166136261u;
  for (unsigned char c : sourcePath) {
    hash ^= c;
    hash *= 16777619u;
  }
  char suffix[16];
  std::snprintf(suffix, sizeof(suffix), "-%08x", hash);
  return (base.empty() ? std::string("extension") : base) + suffix;
}

std::string ExtensionPermissionSummary(const ExtensionManifest& manifest, size_t maxItems) {
  std::vector<std::string> items = manifest.permissions;
  if (items.empty() && !manifest.hostPermissions.empty()) items = manifest.hostPermissions;

  std::string out;
  const size_t shown = std::min(items.size(), maxItems);
  for (size_t i = 0; i < shown; ++i) {
    if (i) out += ", ";
    out += items[i];
  }
  if (items.size() > shown) out += " +" + std::to_string(items.size() - shown);
  if (out.empty()) out = "no permissions";

  if (!manifest.matches.empty())
    out += " · " + std::to_string(manifest.matches.size()) + " site(s)";
  return out;
}

}  // namespace f4
