#pragma once
// Minimal JSON reader for extension manifests and release payloads. No dependencies, no
// writing: just enough to read the fields we display and validate.
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace f4 {

struct JsonValue {
  enum class Type { Null, Bool, Number, String, Array, Object };

  Type type = Type::Null;
  bool boolValue = false;
  double numberValue = 0.0;
  std::string stringValue;
  std::vector<JsonValue> arrayValue;
  std::vector<std::pair<std::string, JsonValue>> objectValue;

  const JsonValue* Find(std::string_view key) const;
  const std::string* GetString(std::string_view key) const;
  bool GetBool(std::string_view key, bool fallback) const;
};

bool ParseJson(std::string_view text, JsonValue* out, std::string* error = nullptr);

}  // namespace f4
