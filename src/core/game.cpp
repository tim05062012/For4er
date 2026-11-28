#include "core/game.h"

#include <algorithm>

#include "core/url.h"

namespace f4 {
namespace {

bool GlobMatchImpl(std::string_view p, std::string_view t, size_t pi, size_t ti) {
  while (pi < p.size()) {
    char pc = p[pi];
    if (pc == '*') {
      // Collapse consecutive stars, then try every suffix length.
      while (pi + 1 < p.size() && p[pi + 1] == '*') ++pi;
      if (pi + 1 == p.size()) return true;
      for (size_t k = ti; k <= t.size(); ++k)
        if (GlobMatchImpl(p, t, pi + 1, k)) return true;
      return false;
    }
    if (ti >= t.size()) return false;
    if (pc == '?') {
      ++pi;
      ++ti;
      continue;
    }
    if (pc != t[ti]) return false;
    ++pi;
    ++ti;
  }
  return ti == t.size();
}

}  // namespace

bool GlobMatch(std::string_view pattern, std::string_view text) {
  std::string p = ToLowerAscii(pattern);
  std::string t = ToLowerAscii(text);
  return GlobMatchImpl(p, t, 0, 0);
}

const GameRule* MatchProcess(const std::vector<GameRule>& rules, std::string_view exeName) {
  if (exeName.empty()) return nullptr;
  for (const GameRule& rule : rules) {
    if (rule.exePattern.empty()) continue;
    if (GlobMatch(rule.exePattern, exeName)) return &rule;
  }
  return nullptr;
}

GameModeEngine::GameModeEngine(int enterHits, int exitHits)
    : enterHits_(std::max(1, enterHits)), exitHits_(std::max(1, exitHits)) {}

bool GameModeEngine::SameGame(const GameRule& other) const {
  return ToLowerAscii(current_.exePattern) == ToLowerAscii(other.exePattern);
}

void GameModeEngine::Reset() {
  active_ = false;
  hits_ = 0;
  misses_ = 0;
  current_ = GameRule{};
}

GameModeEngine::Transition GameModeEngine::Observe(const GameRule* detected) {
  if (!active_) {
    if (!detected) {
      hits_ = 0;
      return Transition::None;
    }
    if (hits_ > 0 && !SameGame(*detected)) {
      current_ = *detected;
      hits_ = 1;
      return Transition::None;
    }
    if (hits_ == 0) current_ = *detected;
    if (++hits_ >= enterHits_) {
      active_ = true;
      misses_ = 0;
      return Transition::Entered;
    }
    return Transition::None;
  }

  if (detected && SameGame(*detected)) {
    misses_ = 0;
    return Transition::None;
  }
  if (detected) {
    // Switched straight from one game to another: stay active, new profile.
    current_ = *detected;
    misses_ = 0;
    return Transition::Entered;
  }
  if (++misses_ >= exitHits_) {
    active_ = false;
    hits_ = 0;
    return Transition::Exited;
  }
  return Transition::None;
}

}  // namespace f4
