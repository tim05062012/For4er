#include "core/config.h"

#include <algorithm>

#include "core/search.h"
#include "core/theme.h"
#include "core/url.h"

namespace f4 {
namespace {

bool TryParseBool(std::string_view v, bool* out) {
  std::string s = ToLowerAscii(Trim(v));
  if (s == "1" || s == "true" || s == "yes" || s == "on") {
    *out = true;
    return true;
  }
  if (s == "0" || s == "false" || s == "no" || s == "off") {
    *out = false;
    return true;
  }
  return false;
}

bool ParseBool(std::string_view v, bool fallback) {
  bool out = fallback;
  if (!TryParseBool(v, &out)) return fallback;
  return out;
}

int ParseInt(std::string_view v, int fallback) {
  std::string s = Trim(v);
  if (s.empty()) return fallback;
  try {
    size_t used = 0;
    int n = std::stoi(s, &used);
    if (used != s.size()) return fallback;
    return n;
  } catch (...) {
    return fallback;
  }
}

struct Entry {
  std::string section;
  std::string key;
  std::string value;
};

std::vector<Entry> Tokenize(std::string_view text, std::vector<std::string>* warnings) {
  std::vector<Entry> entries;
  std::string section;
  size_t lineNo = 0;
  size_t pos = 0;
  while (pos <= text.size()) {
    size_t nl = text.find('\n', pos);
    std::string_view line = text.substr(pos, (nl == std::string_view::npos ? text.size() : nl) - pos);
    pos = (nl == std::string_view::npos) ? text.size() + 1 : nl + 1;
    ++lineNo;
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    std::string trimmed = Trim(line);
    if (trimmed.empty() || trimmed[0] == '#' || trimmed[0] == ';') continue;
    if (trimmed.front() == '[' && trimmed.back() == ']') {
      section = Trim(std::string_view(trimmed).substr(1, trimmed.size() - 2));
      continue;
    }
    size_t eq = trimmed.find('=');
    if (eq == std::string::npos) {
      if (warnings) warnings->push_back("line " + std::to_string(lineNo) + ": ignored (no '=')");
      continue;
    }
    entries.push_back({section, Trim(std::string_view(trimmed).substr(0, eq)),
                       Trim(std::string_view(trimmed).substr(eq + 1))});
  }
  return entries;
}

std::string Escape(std::string_view v) { return std::string(v); }

}  // namespace

Config Config::Defaults() {
  Config c;
  c.games = {
      {"cs2.exe", "CS2", "Counter-Strike 2"},
      {"csgo.exe", "CS2", "CS:GO"},
      {"valorant.exe", "Valorant", "VALORANT"},
      {"VALORANT-Win64-Shipping.exe", "Valorant", "VALORANT"},
      {"r5apex.exe", "", "Apex Legends"},
      {"TslGame.exe", "", "PUBG"},
      {"FortniteClient-Win64-Shipping.exe", "", "Fortnite"},
      {"dota2.exe", "", "Dota 2"},
      {"League of Legends.exe", "", "League of Legends"},
      {"Overwatch.exe", "", "Overwatch 2"},
      {"RustClient.exe", "", "Rust"},
      {"GTA5.exe", "", "GTA V"},
      {"eldenring.exe", "", "Elden Ring"},
      {"cyberpunk2077.exe", "", "Cyberpunk 2077"},
      {"witcher3.exe", "", "The Witcher 3"},
      {"Minecraft.Windows.exe", "", "Minecraft"},
  };
  return c;
}

Config Config::Parse(std::string_view text, std::vector<std::string>* warnings) {
  Config c = Defaults();
  c.games.clear();
  c.workspaces.clear();
  for (const Entry& e : Tokenize(text, warnings)) {
    std::string section = ToLowerAscii(e.section);
    if (section == "browser") {
      if (e.key == "homepage") c.homepage = e.value;
      else if (e.key == "search") c.search = e.value;
      else if (e.key == "game_mode") c.gameMode = ParseBool(e.value, c.gameMode);
      else if (e.key == "suspend_background") c.suspendBackground = ParseBool(e.value, c.suspendBackground);
      else if (e.key == "restore_session") c.restoreSession = ParseBool(e.value, c.restoreSession);
      else if (e.key == "dnd") c.dndInGameMode = ParseBool(e.value, c.dndInGameMode);
      else if (e.key == "switch_workspace") c.switchWorkspace = ParseBool(e.value, c.switchWorkspace);
      else if (e.key == "lower_priority") c.lowerPriorityInGameMode = ParseBool(e.value, c.lowerPriorityInGameMode);
      else if (e.key == "poll_ms") c.pollMs = std::clamp(ParseInt(e.value, c.pollMs), 250, 30000);
      else if (e.key == "discard_after") c.discardAfterMinutes = std::clamp(ParseInt(e.value, c.discardAfterMinutes), 0, 1440);
      else if (e.key == "theme") {
        if (e.value.empty() || f4::FindTheme(e.value)) {
          if (!e.value.empty()) c.theme = e.value;
        } else if (warnings) {
          warnings->push_back("unknown theme '" + e.value + "', using " + c.theme);
        }
      } else if (e.key == "engine") {
        if (e.value.empty() || f4::FindSearchEngine(e.value)) {
          if (!e.value.empty()) c.searchEngine = e.value;
        } else if (warnings) {
          warnings->push_back("unknown engine '" + e.value + "', using " + c.searchEngine);
        }
      } else if (warnings) {
        warnings->push_back("unknown key [browser] " + e.key);
      }
    } else if (section == "games") {
      // key = exe pattern, value = optional workspace name
      GameRule rule;
      rule.exePattern = e.key;
      rule.workspace = e.value;
      rule.label = e.value.empty() ? e.key : e.value;
      c.games.push_back(rule);
    } else if (section.rfind("workspace:", 0) == 0) {
      std::string name = Trim(std::string_view(e.section).substr(10));
      if (name.empty()) {
        if (warnings) warnings->push_back("empty workspace name");
        continue;
      }
      Workspace* ws = c.FindWorkspace(name);
      if (!ws) {
        c.workspaces.push_back({name, {}});
        ws = &c.workspaces.back();
      }
      if (e.key == "tab" && !e.value.empty()) ws->tabs.push_back(e.value);
      else if (e.key == "url" && !e.value.empty()) ws->tabs.push_back(e.value);
      else if (warnings) warnings->push_back("unknown key [workspace:" + name + "] " + e.key);
    } else if (section == "session") {
      // runtime state, handled by the shell; ignored here on purpose
    } else if (section == "cookies") {
      if (e.key == "forget" && !e.value.empty()) c.AddForgetSite(e.value);
      else if (warnings) warnings->push_back("unknown key [cookies] " + e.key);
    } else {
      if (warnings) warnings->push_back("unknown section [" + e.section + "]");
    }
  }
  if (c.games.empty()) c.games = Config::Defaults().games;
  return c;
}

std::string Config::Serialize() const {
  std::string out;
  out += "# For4er configuration. Edit freely; unknown lines are ignored on load.\n";
  out += "[browser]\n";
  out += "homepage=" + Escape(homepage) + "\n";
  out += "search=" + Escape(search) + "\n";
  out += "engine=" + Escape(searchEngine) + "\n";
  out += "theme=" + Escape(theme) + "\n";
  out += std::string("game_mode=") + (gameMode ? "1" : "0") + "\n";
  out += std::string("suspend_background=") + (suspendBackground ? "1" : "0") + "\n";
  out += std::string("restore_session=") + (restoreSession ? "1" : "0") + "\n";
  out += std::string("dnd=") + (dndInGameMode ? "1" : "0") + "\n";
  out += std::string("switch_workspace=") + (switchWorkspace ? "1" : "0") + "\n";
  out += std::string("lower_priority=") + (lowerPriorityInGameMode ? "1" : "0") + "\n";
  out += "poll_ms=" + std::to_string(pollMs) + "\n";
  out += "discard_after=" + std::to_string(discardAfterMinutes) + "\n";
  out += "\n# exe pattern = workspace name (blank = no tab switching)\n";
  out += "[games]\n";
  for (const GameRule& g : games) out += g.exePattern + "=" + g.workspace + "\n";
  for (const Workspace& w : workspaces) {
    if (w.tabs.empty()) continue;
    out += "\n[workspace:" + w.name + "]\n";
    for (const std::string& t : w.tabs) out += "tab=" + t + "\n";
  }
  if (!forgetSites.empty()) {
    out += "\n# cookies cleared for these hosts every time For4er starts\n[cookies]\n";
    for (const std::string& site : forgetSites) out += "forget=" + site + "\n";
  }
  return out;
}

bool Config::AddForgetSite(std::string_view host) {
  const std::string site = ToLowerAscii(Trim(host));
  if (site.empty()) return false;
  if (IsForgetSite(site)) return false;
  forgetSites.push_back(site);
  return true;
}

bool Config::RemoveForgetSite(std::string_view host) {
  const std::string site = ToLowerAscii(Trim(host));
  const auto it = std::remove(forgetSites.begin(), forgetSites.end(), site);
  const bool removed = it != forgetSites.end();
  forgetSites.erase(it, forgetSites.end());
  return removed;
}

bool Config::IsForgetSite(std::string_view host) const {
  const std::string site = ToLowerAscii(Trim(host));
  return std::find(forgetSites.begin(), forgetSites.end(), site) != forgetSites.end();
}

const Workspace* Config::FindWorkspace(std::string_view name) const {
  for (const Workspace& w : workspaces)
    if (ToLowerAscii(w.name) == ToLowerAscii(name)) return &w;
  return nullptr;
}

Workspace* Config::FindWorkspace(std::string_view name) {
  for (Workspace& w : workspaces)
    if (ToLowerAscii(w.name) == ToLowerAscii(name)) return &w;
  return nullptr;
}

bool Config::ApplySetting(std::string_view key, std::string_view value, std::string* error) {
  auto fail = [&](const std::string& message) {
    if (error) *error = message;
    return false;
  };
  const std::string k(key);
  const std::string v = Trim(value);

  if (k == "theme") {
    if (!f4::FindTheme(v)) return fail("unknown theme '" + v + "'");
    theme = v;
    return true;
  }
  if (k == "engine") {
    if (!f4::FindSearchEngine(v)) return fail("unknown search engine '" + v + "'");
    searchEngine = v;
    return true;
  }
  if (k == "homepage") {
    if (v.empty()) return fail("homepage cannot be empty");
    homepage = v;
    return true;
  }
  if (k == "search") {
    if (v.empty()) return fail("search template cannot be empty");
    search = v;
    return true;
  }
  if (k == "discard_after") {
    const int n = ParseInt(v, -1);
    if (n < 0 || n > 1440) return fail("discard_after must be between 0 and 1440 minutes");
    discardAfterMinutes = n;
    return true;
  }
  if (k == "poll_ms") {
    const int n = ParseInt(v, -1);
    if (n < 250 || n > 30000) return fail("poll_ms must be between 250 and 30000");
    pollMs = n;
    return true;
  }

  bool* flag = nullptr;
  if (k == "game_mode") flag = &gameMode;
  else if (k == "suspend_background") flag = &suspendBackground;
  else if (k == "restore_session") flag = &restoreSession;
  else if (k == "dnd") flag = &dndInGameMode;
  else if (k == "switch_workspace") flag = &switchWorkspace;
  else if (k == "lower_priority") flag = &lowerPriorityInGameMode;
  if (flag) {
    bool parsed = false;
    if (!TryParseBool(v, &parsed)) return fail("expected a boolean for " + k);
    *flag = parsed;
    return true;
  }

  return fail("unknown setting '" + k + "'");
}

}  // namespace f4
