#pragma once
#include <string>
#include <string_view>
#include <vector>

#include "core/config.h"

namespace f4 {

struct SearchEngine {
  std::string id;
  std::string label;
  std::string templateUrl;  // contains %s
};

const std::vector<SearchEngine>& SearchEngines();
const SearchEngine* FindSearchEngine(std::string_view id);

// Engine template when a known engine is selected, otherwise the custom `search` value.
std::string EffectiveSearchTemplate(const Config& cfg);

}  // namespace f4
