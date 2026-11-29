#pragma once
// for4er.ini model. Deliberately a flat, human-editable key=value format:
// no JSON dependency, no binary blob, users can fix their config in Notepad.
#include <string>
#include <string_view>
#include <vector>

namespace f4 {

struct GameRule {
  std::string exePattern;   // case-insensitive, supports * and ?
  std::string workspace;    // optional tab set applied while the game runs
  std::string label;        // display name; falls back to exePattern
};

struct Workspace {
  std::string name;
  std::vector<std::string> tabs;
};

struct Config {
  std::string homepage = "for4er://newtab";
  std::string search = "https://duckduckgo.com/?q=%s";  // used when engine=custom
  std::string searchEngine = "duckduckgo";
  std::string theme = "forge";
  bool gameMode = true;
  bool suspendBackground = true;   // low-memory tier for background tabs while gaming
  bool restoreSession = true;
  bool dndInGameMode = true;       // block notifications while gaming
  bool switchWorkspace = true;     // swap tab sets per game
  bool lowerPriorityInGameMode = true;
  int pollMs = 1500;
  int discardAfterMinutes = 15;  // 0 = never auto-park background tabs
  std::vector<std::string> forgetSites;  // cookies cleared for these hosts on startup
  std::vector<GameRule> games;
  std::vector<Workspace> workspaces;

  static Config Defaults();

  // Tolerant parser: unknown sections/keys are collected into warnings, never fatal.
  static Config Parse(std::string_view text, std::vector<std::string>* warnings = nullptr);
  std::string Serialize() const;

  // Validated mutation used by the settings page. Returns false and fills `error` when
  // the key is unknown or the value is invalid; the config is left untouched then.
  bool ApplySetting(std::string_view key, std::string_view value, std::string* error = nullptr);

  bool AddForgetSite(std::string_view host);
  bool RemoveForgetSite(std::string_view host);
  bool IsForgetSite(std::string_view host) const;

  const Workspace* FindWorkspace(std::string_view name) const;
  Workspace* FindWorkspace(std::string_view name);
};

}  // namespace f4
