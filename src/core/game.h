#pragma once
// Game detection policy: exe matching plus a hysteresis state machine.
// Kept pure so the "alt-tab must not thrash game mode" behaviour is unit tested.
#include <string>
#include <string_view>
#include <vector>

#include "core/config.h"

namespace f4 {

// Case-insensitive glob with '*' and '?'.
bool GlobMatch(std::string_view pattern, std::string_view text);

// First rule whose pattern matches the process exe name, or nullptr.
const GameRule* MatchProcess(const std::vector<GameRule>& rules, std::string_view exeName);

class GameModeEngine {
 public:
  enum class Transition { None, Entered, Exited };

  explicit GameModeEngine(int enterHits = 2, int exitHits = 3);

  // Feed one foreground sample. `detected` is null when the foreground app is not a game.
  Transition Observe(const GameRule* detected);

  bool active() const { return active_; }
  const GameRule& current() const { return current_; }
  bool SameGame(const GameRule& other) const;

  // Drops detection state, e.g. after a manual override.
  void Reset();

 private:
  int enterHits_;
  int exitHits_;
  bool active_ = false;
  GameRule current_;
  int hits_ = 0;
  int misses_ = 0;
};

}  // namespace f4
