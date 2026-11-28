#include "core/search.h"

namespace f4 {

const std::vector<SearchEngine>& SearchEngines() {
  static const std::vector<SearchEngine> kEngines = {
      {"duckduckgo", "DuckDuckGo", "https://duckduckgo.com/?q=%s"},
      {"google", "Google", "https://www.google.com/search?q=%s"},
      {"bing", "Bing", "https://www.bing.com/search?q=%s"},
      {"brave", "Brave Search", "https://search.brave.com/search?q=%s"},
      {"startpage", "Startpage", "https://www.startpage.com/sp/search?query=%s"},
      {"yandex", "Yandex", "https://yandex.com/search/?text=%s"},
      {"ecosia", "Ecosia", "https://www.ecosia.org/search?q=%s"},
      {"wikipedia", "Wikipedia", "https://en.wikipedia.org/w/index.php?search=%s"},
      {"custom", "Custom (for4er.ini)", ""},
  };
  return kEngines;
}

const SearchEngine* FindSearchEngine(std::string_view id) {
  for (const SearchEngine& e : SearchEngines())
    if (e.id == id) return &e;
  return nullptr;
}

std::string EffectiveSearchTemplate(const Config& cfg) {
  if (const SearchEngine* engine = FindSearchEngine(cfg.searchEngine)) {
    if (engine->id != "custom" && !engine->templateUrl.empty()) return engine->templateUrl;
  }
  return cfg.search;
}

}  // namespace f4
