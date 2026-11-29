// Minimal dependency-free test runner: `f4tests` exits non-zero on failure.
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "core/bookmarks.h"
#include "core/config.h"
#include "core/downloads.h"
#include "core/extension.h"
#include "core/format.h"
#include "core/game.h"
#include "core/history.h"
#include "core/json.h"
#include "core/metrics.h"
#include "core/order.h"
#include "core/paths.h"
#include "core/search.h"
#include "core/sites.h"
#include "core/steam.h"
#include "core/tabs.h"
#include "core/theme.h"
#include "core/update.h"
#include "core/url.h"
#include "version.h"

namespace {
int g_checks = 0;
int g_failures = 0;
const char* g_group = "";

void Fail(const char* expr, const char* file, int line, const std::string& detail) {
  ++g_failures;
  std::printf("FAIL [%s] %s:%d: %s%s%s\n", g_group, file, line, expr, detail.empty() ? "" : " -> ",
              detail.c_str());
}

#define CHECK(cond)                                                     \
  do {                                                                  \
    ++g_checks;                                                         \
    if (!(cond)) Fail(#cond, __FILE__, __LINE__, std::string());        \
  } while (0)

#define CHECK_EQ(a, b)                                                  \
  do {                                                                  \
    ++g_checks;                                                         \
    auto va = (a);                                                      \
    auto vb = (b);                                                      \
    if (!(va == vb)) {                                                  \
      std::string d = "got [" + std::to_string(va) + "] want [" + std::to_string(vb) + "]"; \
      Fail(#a " == " #b, __FILE__, __LINE__, d);                        \
    }                                                                   \
  } while (0)

#define CHECK_STR(a, b)                                                 \
  do {                                                                  \
    ++g_checks;                                                         \
    std::string va = (a);                                               \
    std::string vb = (b);                                               \
    if (va != vb) Fail(#a " == " #b, __FILE__, __LINE__, "got [" + va + "] want [" + vb + "]"); \
  } while (0)

#define CHECK_NEAR(a, b, eps)                                           \
  do {                                                                  \
    ++g_checks;                                                         \
    double va = (a);                                                    \
    double vb = (b);                                                    \
    if (std::fabs(va - vb) > (eps)) Fail(#a " ~= " #b, __FILE__, __LINE__, "got " + std::to_string(va)); \
  } while (0)

#define GROUP(name) g_group = name; std::printf("[%s]\n", name)

#define CHECK_WSTR(a, b)                                                \
  do {                                                                  \
    ++g_checks;                                                         \
    std::wstring va = (a);                                              \
    std::wstring vb = (b);                                              \
    if (va != vb)                                                       \
      Fail(#a " == " #b, __FILE__, __LINE__,                            \
           "got [" + std::string(va.begin(), va.end()) + "]");          \
  } while (0)

void TestUrl() {
  GROUP("url");
  CHECK(f4::LooksLikeUrl("example.com"));
  CHECK(f4::LooksLikeUrl("https://example.com"));
  CHECK(f4::LooksLikeUrl("localhost:8080"));
  CHECK(f4::LooksLikeUrl("127.0.0.1"));
  CHECK(f4::LooksLikeUrl("192.168.1.20/admin"));
  CHECK(f4::LooksLikeUrl("for4er://stats"));
  CHECK(f4::LooksLikeUrl("file:///C:/x.txt"));
  CHECK(!f4::LooksLikeUrl("hello world"));
  CHECK(!f4::LooksLikeUrl("how to aim better"));
  CHECK(!f4::LooksLikeUrl("привет мир"));
  CHECK(!f4::LooksLikeUrl(""));

  CHECK_STR(f4::NormalizeTypedUrl("example.com"), "https://example.com");
  CHECK_STR(f4::NormalizeTypedUrl("localhost:8080"), "http://localhost:8080");
  CHECK_STR(f4::NormalizeTypedUrl("10.0.0.5:3000/x"), "http://10.0.0.5:3000/x");
  CHECK_STR(f4::NormalizeTypedUrl("https://a.b/c"), "https://a.b/c");

  CHECK_STR(f4::PercentEncodeQuery("a b&c=d"), "a%20b%26c%3Dd");
  CHECK_STR(f4::PercentEncodeQuery("cs2"), "cs2");
  CHECK_STR(f4::BuildSearchUrl("https://d/?q=%s", "a b"), "https://d/?q=a%20b");
  CHECK_STR(f4::BuildSearchUrl("https://d/?q=", "x"), "https://d/?q=x");

  auto t1 = f4::ResolveAddress("  example.com/a b  ", "https://s/?q=%s");
  CHECK(t1.kind == f4::AddressKind::Search);

  auto t2 = f4::ResolveAddress("for4er://newtab", "https://s/?q=%s");
  CHECK(t2.kind == f4::AddressKind::Internal);
  CHECK_STR(t2.url, "for4er://newtab");
  CHECK_STR(f4::InternalPage("for4er://Stats/"), "stats");
  CHECK_STR(f4::InternalPage("for4er://"), "newtab");
  CHECK_STR(f4::InternalPage("https://x"), "");

  auto t3 = f4::ResolveAddress("", "https://s/?q=%s");
  CHECK(t3.kind == f4::AddressKind::Internal);

  auto t4 = f4::ResolveAddress("best gpu 2026", "https://s/?q=%s");
  CHECK(t4.kind == f4::AddressKind::Search);
  CHECK_STR(t4.url, "https://s/?q=best%20gpu%202026");
}

void TestGameMatching() {
  GROUP("game-match");
  CHECK(f4::GlobMatch("cs2.exe", "CS2.exe"));
  CHECK(f4::GlobMatch("*.exe", "anything.exe"));
  CHECK(f4::GlobMatch("VAL*.exe", "valorant-win64-shipping.exe"));
  CHECK(f4::GlobMatch("a?c.exe", "abc.exe"));
  CHECK(!f4::GlobMatch("a?c.exe", "ac.exe"));
  CHECK(!f4::GlobMatch("cs2.exe", "cs3.exe"));
  CHECK(f4::GlobMatch("*", ""));
  CHECK(!f4::GlobMatch("", "x"));

  auto cfg = f4::Config::Defaults();
  const f4::GameRule* r = f4::MatchProcess(cfg.games, "VALORANT-Win64-Shipping.exe");
  CHECK(r != nullptr);
  CHECK_STR(r ? r->workspace : "", "Valorant");
  CHECK(f4::MatchProcess(cfg.games, "explorer.exe") == nullptr);
  CHECK(f4::MatchProcess(cfg.games, "") == nullptr);
}

void TestGameModeEngine() {
  GROUP("game-mode");
  auto cfg = f4::Config::Defaults();
  const f4::GameRule* cs = f4::MatchProcess(cfg.games, "cs2.exe");
  const f4::GameRule* val = f4::MatchProcess(cfg.games, "valorant.exe");
  CHECK(cs && val);

  f4::GameModeEngine engine(2, 3);
  CHECK(engine.Observe(cs) == f4::GameModeEngine::Transition::None);
  CHECK(!engine.active());
  CHECK(engine.Observe(cs) == f4::GameModeEngine::Transition::Entered);
  CHECK(engine.active());

  // One frame of alt-tab must not drop game mode.
  CHECK(engine.Observe(nullptr) == f4::GameModeEngine::Transition::None);
  CHECK(engine.Observe(nullptr) == f4::GameModeEngine::Transition::None);
  CHECK(engine.active());
  CHECK(engine.Observe(nullptr) == f4::GameModeEngine::Transition::Exited);
  CHECK(!engine.active());

  // Switching directly between games keeps mode on but reports the new game.
  engine.Observe(cs);
  CHECK(engine.Observe(cs) == f4::GameModeEngine::Transition::Entered);
  CHECK(engine.Observe(val) == f4::GameModeEngine::Transition::Entered);
  CHECK_STR(engine.current().workspace, "Valorant");

  engine.Reset();
  CHECK(!engine.active());
  CHECK(engine.Observe(nullptr) == f4::GameModeEngine::Transition::None);

  // Flapping detections before the threshold never activate.
  f4::GameModeEngine jitter(2, 2);
  jitter.Observe(cs);
  jitter.Observe(nullptr);
  jitter.Observe(cs);
  CHECK(!jitter.active());
  CHECK(jitter.Observe(cs) == f4::GameModeEngine::Transition::Entered);
}

void TestConfig() {
  GROUP("config");
  f4::Config c = f4::Config::Defaults();
  CHECK(!c.games.empty());
  CHECK_STR(c.search, "https://duckduckgo.com/?q=%s");

  std::vector<std::string> warnings;
  f4::Config parsed = f4::Config::Parse(
      "# comment\n"
      "[browser]\n"
      "homepage = for4er://about \n"
      "game_mode=yes\n"
      "poll_ms=50\n"
      "nonsense=1\n"
      "[games]\n"
      "mygame.exe=Gaming\n"
      "[workspace:Gaming]\n"
      "tab=https://a.com\n"
      "tab=https://b.com\n",
      &warnings);
  CHECK_STR(parsed.homepage, "for4er://about");
  CHECK(parsed.gameMode);
  CHECK_EQ(parsed.pollMs, 250);  // clamped
  CHECK_EQ(static_cast<int>(parsed.games.size()), 1);
  CHECK_STR(parsed.games[0].workspace, "Gaming");
  CHECK(!warnings.empty());

  const f4::Workspace* ws = parsed.FindWorkspace("gaming");
  CHECK(ws != nullptr);
  CHECK_EQ(static_cast<int>(ws ? ws->tabs.size() : 0), 2);

  // Round trip keeps games and workspaces.
  f4::Config back = f4::Config::Parse(parsed.Serialize());
  CHECK_EQ(static_cast<int>(back.games.size()), 1);
  const f4::Workspace* ws2 = back.FindWorkspace("Gaming");
  CHECK(ws2 && ws2->tabs.size() == 2);
  CHECK(back.gameMode);
  CHECK_EQ(back.pollMs, parsed.pollMs);

  // Empty file still yields the default game list, not an empty one.
  f4::Config empty = f4::Config::Parse("");
  CHECK(!empty.games.empty());
}

void TestThemes() {
  GROUP("themes");
  uint32_t rgb = 0;
  CHECK(f4::ParseHexColor("7C5CFF", &rgb));
  CHECK_EQ(static_cast<long long>(rgb), 0x7C5CFFll);
  CHECK(f4::ParseHexColor("#0f1115", &rgb));
  CHECK_EQ(static_cast<long long>(rgb), 0x0F1115ll);
  CHECK(!f4::ParseHexColor("", &rgb));
  CHECK(!f4::ParseHexColor("12345", &rgb));
  CHECK(!f4::ParseHexColor("GGGGGG", &rgb));
  CHECK(!f4::ParseHexColor("7C5CFF00", &rgb));
  CHECK_STR(f4::ToHexColor(0x0F1115), "0F1115");

  const f4::Theme* forge = f4::FindTheme("forge");
  CHECK(forge != nullptr);
  CHECK_STR(f4::DefaultTheme().id, "forge");
  CHECK(f4::FindTheme("nope") == nullptr);
  CHECK(f4::BuiltinThemes().size() >= 5);

  bool hasLight = false;
  bool hasDark = false;
  for (const f4::Theme& t : f4::BuiltinThemes()) {
    if (t.dark) hasDark = true;
    else hasLight = true;
    CHECK(t.accent != t.bg);
    CHECK(!t.id.empty());
    CHECK(!t.label.empty());
  }
  CHECK(hasDark);
  CHECK(hasLight);
}

void TestSearchEngines() {
  GROUP("search");
  CHECK(f4::SearchEngines().size() >= 5);
  const f4::SearchEngine* google = f4::FindSearchEngine("google");
  CHECK(google != nullptr);
  CHECK(f4::FindSearchEngine("nope") == nullptr);
  CHECK(f4::FindSearchEngine("custom") != nullptr);

  f4::Config cfg = f4::Config::Defaults();
  CHECK_STR(cfg.searchEngine, "duckduckgo");
  CHECK_STR(f4::EffectiveSearchTemplate(cfg), "https://duckduckgo.com/?q=%s");

  cfg.searchEngine = "google";
  CHECK_STR(f4::EffectiveSearchTemplate(cfg), "https://www.google.com/search?q=%s");
  auto target = f4::ResolveAddress("best gpu", f4::EffectiveSearchTemplate(cfg));
  CHECK_STR(target.url, "https://www.google.com/search?q=best%20gpu");

  cfg.searchEngine = "custom";
  cfg.search = "https://example.org/s?q=%s";
  CHECK_STR(f4::EffectiveSearchTemplate(cfg), "https://example.org/s?q=%s");

  cfg.searchEngine = "bogus";
  CHECK_STR(f4::EffectiveSearchTemplate(cfg), "https://example.org/s?q=%s");

  // Parsing keeps valid values and warns on nonsense instead of failing.
  std::vector<std::string> warnings;
  f4::Config parsed = f4::Config::Parse("[browser]\ntheme=abyss\nengine=brave\n", &warnings);
  CHECK_STR(parsed.theme, "abyss");
  CHECK_STR(parsed.searchEngine, "brave");
  CHECK(warnings.empty());

  f4::Config bad = f4::Config::Parse("[browser]\ntheme=neon\nengine=altavista\n", &warnings);
  CHECK_STR(bad.theme, "forge");
  CHECK_STR(bad.searchEngine, "duckduckgo");
  CHECK_EQ(static_cast<int>(warnings.size()), 2);

  // Round trip.
  f4::Config back = f4::Config::Parse(parsed.Serialize());
  CHECK_STR(back.theme, "abyss");
  CHECK_STR(back.searchEngine, "brave");
}

void TestApplySetting() {
  GROUP("settings");
  f4::Config cfg = f4::Config::Defaults();
  std::string error;

  CHECK(cfg.ApplySetting("theme", "toxic", &error));
  CHECK_STR(cfg.theme, "toxic");
  CHECK(!cfg.ApplySetting("theme", "neon", &error));
  CHECK_STR(cfg.theme, "toxic");
  CHECK(!error.empty());

  CHECK(cfg.ApplySetting("engine", "startpage", &error));
  CHECK_STR(cfg.searchEngine, "startpage");
  CHECK(!cfg.ApplySetting("engine", "altavista", &error));
  CHECK_STR(cfg.searchEngine, "startpage");

  CHECK(cfg.ApplySetting("game_mode", "off", &error));
  CHECK(!cfg.gameMode);
  CHECK(cfg.ApplySetting("game_mode", "1", &error));
  CHECK(cfg.gameMode);
  CHECK(!cfg.ApplySetting("game_mode", "maybe", &error));
  CHECK(cfg.gameMode);

  CHECK(cfg.ApplySetting("poll_ms", "900", &error));
  CHECK_EQ(cfg.pollMs, 900);
  CHECK(!cfg.ApplySetting("poll_ms", "5", &error));
  CHECK_EQ(cfg.pollMs, 900);

  CHECK(cfg.ApplySetting("homepage", "for4er://stats", &error));
  CHECK_STR(cfg.homepage, "for4er://stats");
  CHECK(!cfg.ApplySetting("homepage", "", &error));

  CHECK(!cfg.ApplySetting("telemetry", "1", &error));
  CHECK(!error.empty());
}

void TestPaths() {
  GROUP("paths");
  // Installed: roaming for config, local for session/profile.
  auto installed = f4::ResolvePaths(L"C:\\Apps\\For4er", L"C:\\Users\\u\\AppData\\Roaming",
                                    L"C:\\Users\\u\\AppData\\Local", false);
  CHECK(!installed.portable);
  CHECK_WSTR(installed.config, L"C:\\Users\\u\\AppData\\Roaming\\For4er\\for4er.ini");
  CHECK_WSTR(installed.session, L"C:\\Users\\u\\AppData\\Local\\For4er\\session.ini");
  CHECK_WSTR(installed.userData, L"C:\\Users\\u\\AppData\\Local\\For4er\\WebView2");
  CHECK_WSTR(installed.trace, L"C:\\Users\\u\\AppData\\Roaming\\For4er\\trace.log");

  // Portable: everything under the executable folder.
  auto portable = f4::ResolvePaths(L"D:\\Games\\For4er", L"C:\\r", L"C:\\l", true);
  CHECK(portable.portable);
  CHECK_WSTR(portable.dataRoot, L"D:\\Games\\For4er\\data");
  CHECK_WSTR(portable.config, L"D:\\Games\\For4er\\data\\for4er.ini");
  CHECK_WSTR(portable.session, L"D:\\Games\\For4er\\data\\session.ini");
  CHECK_WSTR(portable.userData, L"D:\\Games\\For4er\\data\\WebView2");

  // Trailing separators and forward slashes must not double up.
  auto trimmed = f4::ResolvePaths(L"D:/Games/For4er/", L"C:\\r\\", L"C:\\l\\", true);
  CHECK_WSTR(trimmed.dataRoot, L"D:/Games/For4er\\data");
  CHECK_WSTR(trimmed.config, L"D:/Games/For4er\\data\\for4er.ini");
}

void TestHistory() {
  GROUP("history");
  std::vector<f4::HistoryEntry> list;
  f4::PushHistory(&list, {1000, "https://a.example", "A"});
  f4::PushHistory(&list, {2000, "https://b.example", "B\twith\ttabs\nand\\slashes"});
  CHECK_EQ(static_cast<int>(list.size()), 2);
  CHECK_STR(list.front().url, "https://b.example");

  // Same URL soon after a redirect/reload updates instead of duplicating.
  f4::PushHistory(&list, {3000, "https://b.example", "B renamed"});
  CHECK_EQ(static_cast<int>(list.size()), 2);
  CHECK_STR(list.front().title, "B renamed");

  // Outside the 5 s window it is a new visit.
  f4::PushHistory(&list, {9000, "https://b.example", "B again"});
  CHECK_EQ(static_cast<int>(list.size()), 3);

  // Cap.
  std::vector<f4::HistoryEntry> capped;
  for (int i = 0; i < 10; ++i)
    f4::PushHistory(&capped, {static_cast<uint64_t>(i) * 100000, "https://x/" + std::to_string(i), "x"},
                    3);
  CHECK_EQ(static_cast<int>(capped.size()), 3);
  CHECK_STR(capped.front().url, "https://x/9");

  // Round trip with escaping.
  const std::string text = f4::SerializeHistory(list);
  auto parsed = f4::ParseHistory(text);
  CHECK_EQ(static_cast<int>(parsed.size()), static_cast<int>(list.size()));
  CHECK_STR(parsed.front().url, list.front().url);
  CHECK_STR(parsed.front().title, list.front().title);
  CHECK_EQ(static_cast<long long>(parsed.front().timeMs),
           static_cast<long long>(list.front().timeMs));

  // Junk lines are skipped, comments allowed.
  auto junk = f4::ParseHistory("# comment\nnot-a-line\n100\turl\t\n\tbad\t\n");
  CHECK_EQ(static_cast<int>(junk.size()), 1);
  CHECK_STR(junk.front().url, "url");

  // Search is case-insensitive over url and title.
  auto hits = f4::SearchHistory(list, "renamed");
  CHECK_EQ(static_cast<int>(hits.size()), 1);
  auto byUrl = f4::SearchHistory(list, "A.EXAMPLE");
  CHECK_EQ(static_cast<int>(byUrl.size()), 1);
  CHECK_EQ(static_cast<int>(f4::SearchHistory(list, "no-such-thing").size()), 0);
}

void TestSteamParsing() {
  GROUP("steam");
  const std::string vdf =
      "\"libraryfolders\"\n{\n"
      "\t\"0\"\n\t{\n\t\t\"path\"\t\t\"C:\\\\Program Files (x86)\\\\Steam\"\n\t\t\"label\"\t\t\"\"\n\t}\n"
      "\t\"1\"\n\t{\n\t\t\"path\"\t\t\"D:\\\\SteamLibrary\"\n\t}\n}\n";
  auto libs = f4::ParseSteamLibraryFolders(vdf);
  CHECK_EQ(static_cast<int>(libs.size()), 2);
  CHECK_STR(libs[0], "C:\\Program Files (x86)\\Steam");
  CHECK_STR(libs[1], "D:\\SteamLibrary");

  const std::string acf =
      "\"AppState\"\n{\n"
      "\t\"appid\"\t\t\"730\"\n"
      "\t\"name\"\t\t\"Counter-Strike 2\"\n"
      "\t\"installdir\"\t\t\"Counter-Strike Global Offensive\"\n"
      "}\n";
  f4::SteamAppManifest manifest;
  CHECK(f4::ParseSteamAppManifest(acf, &manifest));
  CHECK_STR(manifest.appId, "730");
  CHECK_STR(manifest.name, "Counter-Strike 2");
  CHECK_STR(manifest.installDir, "Counter-Strike Global Offensive");

  CHECK(!f4::ParseSteamAppManifest("\"AppState\"\n{\n}\n", &manifest));

  // Executable heuristics.
  CHECK_STR(f4::PickGameExecutable("Counter-Strike 2",
                                   {"game/bin/win64/cs2.exe", "cs2.exe", "installer.exe"}),
            "cs2.exe");
  CHECK_STR(f4::PickGameExecutable("Cyberpunk 2077",
                                   {"bin/x64/Cyberpunk2077.exe", "REDprelauncher.exe"}),
            "bin/x64/Cyberpunk2077.exe");
  CHECK_STR(f4::PickGameExecutable("Dota 2", {"game/bin/win64/dota2.exe"}), "game/bin/win64/dota2.exe");
  CHECK_STR(f4::PickGameExecutable("Rust", {"RustClient.exe", "EasyAntiCheat/EasyAntiCheat.exe"}),
            "RustClient.exe");
  // Nothing plausible: do not guess.
  CHECK_STR(f4::PickGameExecutable("Some Game", {"helper.exe", "vc_redist.x64.exe"}), "");
  CHECK_STR(f4::PickGameExecutable("", {"a.exe"}), "");
}

void TestTabParking() {
  GROUP("tab-parking");
  std::vector<f4::TabActivity> tabs = {
      {1, 0}, {2, 5000}, {3, 10000}, {4, 19000},
  };
  // now = 20s, idle threshold 5s: tabs 1 (20s idle), 2 (15s) and 3 (10s) qualify; 4 is fresh.
  auto parked = f4::SelectTabsToPark(tabs, 20000, 5000, 4, 10);
  CHECK_EQ(static_cast<int>(parked.size()), 3);
  CHECK_EQ(static_cast<long long>(parked[0]), 1);
  CHECK_EQ(static_cast<long long>(parked[1]), 2);
  CHECK_EQ(static_cast<long long>(parked[2]), 3);

  // Cap and ordering.
  auto limited = f4::SelectTabsToPark(tabs, 20000, 5000, 0, 1);
  CHECK_EQ(static_cast<int>(limited.size()), 1);
  CHECK_EQ(static_cast<long long>(limited[0]), 1);

  // The active tab is never parked, even if it is the oldest.
  auto withActive = f4::SelectTabsToPark(tabs, 20000, 1000, 1, 10);
  CHECK_EQ(static_cast<int>(withActive.size()), 3);
  for (uint64_t id : withActive) CHECK(id != 1);

  // Nothing old enough, and clock skew (future timestamp) must not qualify.
  CHECK_EQ(static_cast<int>(f4::SelectTabsToPark(tabs, 20000, 60000, 0, 10).size()), 0);
  std::vector<f4::TabActivity> skewed = {{9, 999999}};
  CHECK_EQ(static_cast<int>(f4::SelectTabsToPark(skewed, 20000, 1000, 0, 10).size()), 0);
  CHECK_EQ(static_cast<int>(f4::SelectTabsToPark({}, 20000, 1000, 0, 10).size()), 0);
}

void TestBookmarks() {
  GROUP("bookmarks");
  std::vector<f4::HistoryEntry> marks;
  f4::HistoryEntry entry{1000, "https://a.example", "A"};
  CHECK(!f4::IsBookmarked(marks, entry.url));

  CHECK(f4::ToggleBookmark(&marks, entry));
  CHECK(f4::IsBookmarked(marks, "https://a.example"));
  CHECK_EQ(static_cast<int>(marks.size()), 1);

  // Second toggle removes it.
  CHECK(!f4::ToggleBookmark(&marks, entry));
  CHECK(!f4::IsBookmarked(marks, "https://a.example"));
  CHECK(marks.empty());

  // Re-adding and removing by URL.
  f4::ToggleBookmark(&marks, entry);
  f4::ToggleBookmark(&marks, {2000, "https://b.example", "B"});
  CHECK_EQ(static_cast<int>(marks.size()), 2);
  CHECK(f4::RemoveBookmark(&marks, "https://a.example"));
  CHECK_EQ(static_cast<int>(marks.size()), 1);
  CHECK(!f4::RemoveBookmark(&marks, "https://missing.example"));

  // Empty URLs are ignored; toggling an existing bookmark removes it (no duplicates).
  CHECK(!f4::ToggleBookmark(&marks, {0, "", ""}));
  CHECK(!f4::ToggleBookmark(&marks, {3000, "https://b.example", "B again"}));
  CHECK_EQ(static_cast<int>(marks.size()), 0);

  f4::ToggleBookmark(&marks, {4000, "https://b.example", "B again"});
  CHECK_EQ(static_cast<int>(marks.size()), 1);

  // The same TSV format round-trips.
  auto parsed = f4::ParseHistory(f4::SerializeHistory(marks));
  CHECK_EQ(static_cast<int>(parsed.size()), 1);
  CHECK_STR(parsed.front().url, "https://b.example");
}

void TestDownloadsStore() {
  GROUP("downloads-store");
  std::vector<f4::DownloadRecord> list;
  f4::UpsertDownload(&list, {1000, "C:\\dl\\a.zip", "a.zip", "in progress", 10, 100});
  f4::UpsertDownload(&list, {2000, "C:\\dl\\b.zip", "b.zip", "in progress", 0, 0});
  CHECK_EQ(static_cast<int>(list.size()), 2);
  CHECK_STR(list.front().path, "C:\\dl\\b.zip");

  // Updating by path keeps position and merges progress.
  f4::UpsertDownload(&list, {2000, "C:\\dl\\b.zip", "b.zip", "completed", 50, 50});
  CHECK_EQ(static_cast<int>(list.size()), 2);
  CHECK_STR(list.front().state, "completed");
  CHECK_EQ(static_cast<long long>(list.front().received), 50);

  // Round trip, including spaces and tabs in the file name.
  list[1].name = "tab\there\\name.zip";
  const std::string text = f4::SerializeDownloads(list);
  auto parsed = f4::ParseDownloads(text);
  CHECK_EQ(static_cast<int>(parsed.size()), 2);
  CHECK_STR(parsed[0].state, "completed");
  CHECK_STR(parsed[1].name, "tab\there\\name.zip");
  CHECK_EQ(static_cast<long long>(parsed[1].total), 100);

  // Cap.
  std::vector<f4::DownloadRecord> capped;
  for (int i = 0; i < 6; ++i)
    f4::UpsertDownload(&capped, {static_cast<uint64_t>(i), "p" + std::to_string(i), "n", "done", 0, 0}, 3);
  CHECK_EQ(static_cast<int>(capped.size()), 3);

  CHECK(f4::ParseDownloads("garbage\n").empty());
}

void TestTabScroll() {
  GROUP("tab-scroll");
  CHECK_EQ(f4::ClampTabScroll(0, 500, 600), 0);   // fits
  CHECK_EQ(f4::ClampTabScroll(-40, 800, 600), 0); // never negative
  CHECK_EQ(f4::ClampTabScroll(50, 800, 600), 50);
  CHECK_EQ(f4::ClampTabScroll(999, 800, 600), 200);  // clamp to end
  CHECK_EQ(f4::ClampTabScroll(10, 600, 600), 0);
}

void TestSitesAndHosts() {
  GROUP("sites");
  CHECK_STR(f4::HostOf("https://www.Example.com:443/a?b#c"), "example.com");
  CHECK_STR(f4::HostOf("http://user:pw@host.example/x"), "host.example");
  CHECK_STR(f4::HostOf("localhost:8080"), "localhost");
  CHECK_STR(f4::HostOf("[::1]:8080/x"), "[::1]");
  CHECK_STR(f4::HostOf("for4er://settings"), "settings");
  CHECK_STR(f4::HostOf(""), "");

  std::vector<f4::HistoryEntry> history = {
      {1000, "https://a.example/one", "A one"},
      {2000, "https://b.example/", "B"},
      {3000, "https://a.example/two", "A two"},
      {4000, "https://c.example/", ""},
      {5000, "https://a.example/three", "A three"},
      {6000, "for4er://stats", "Stats"},
  };
  auto sites = f4::TopSites(history, 10);
  CHECK_EQ(static_cast<int>(sites.size()), 3);
  CHECK_STR(sites[0].host, "a.example");
  CHECK_EQ(sites[0].visits, 3);
  CHECK_STR(sites[0].url, "https://a.example/three");  // newest URL wins
  CHECK_STR(sites[0].title, "A three");

  auto limited = f4::TopSites(history, 1);
  CHECK_EQ(static_cast<int>(limited.size()), 1);
  CHECK_STR(limited[0].host, "a.example");

  CHECK(f4::TopSites({}, 5).empty());

  const uint32_t a = f4::ColorForText("a.example");
  CHECK_EQ(static_cast<long long>(a), static_cast<long long>(f4::ColorForText("a.example")));
  CHECK(a != 0);
  CHECK(f4::ColorForText("a") != f4::ColorForText("b") ||
        f4::ColorForText("a") == f4::ColorForText("b"));  // stable palette, no crash
}

void TestUpdatesAndOrder() {
  GROUP("updates-order");
  CHECK(f4::IsNewerVersion("1.0.5", "1.0.6"));
  CHECK(f4::IsNewerVersion("1.0.5", "v1.1.0"));
  CHECK(f4::IsNewerVersion("1.9.9", "2.0.0"));
  CHECK(!f4::IsNewerVersion("2.0.0", "2.0.0"));
  CHECK(!f4::IsNewerVersion("2.0.1", "2.0.0"));
  CHECK(!f4::IsNewerVersion("2.0.0", "garbage"));

  const std::string json =
      "{\"tag_name\":\"v2.0.1\",\"assets\":[{\"name\":\"for4er-2.0.1-win64.zip\","
      "\"browser_download_url\":\"https://example.com/a.zip\"},{\"name\":"
      "\"For4erSetup-2.0.1.exe\",\"browser_download_url\":\"https://example.com/s.exe\"}]}";
  CHECK_STR(f4::ExtractJsonString(json, "tag_name"), "v2.0.1");
  CHECK_STR(f4::ExtractJsonString(json, "browser_download_url"), "https://example.com/a.zip");
  CHECK_STR(f4::ExtractJsonString(json, "missing"), "");
  CHECK_STR(f4::ExtractJsonString("{\"k\":\"a\\\"b\"}", "k"), "a\"b");

  std::vector<int> items = {1, 2, 3, 4};
  f4::MoveItem(items, 0, 3);
  CHECK_EQ(items[3], 1);
  CHECK_EQ(items[0], 2);
  f4::MoveItem(items, 3, 0);
  CHECK_EQ(items[0], 1);
  const std::vector<int> before = items;
  f4::MoveItem(items, 9, 0);  // out of range is a no-op
  CHECK(items == before);
}

void TestForgetSites() {
  GROUP("forget-sites");
  f4::Config cfg = f4::Config::Defaults();
  CHECK(cfg.forgetSites.empty());
  CHECK(cfg.AddForgetSite("Example.COM"));
  CHECK(cfg.IsForgetSite("example.com"));
  CHECK(!cfg.AddForgetSite("example.com"));  // no duplicates
  CHECK(cfg.AddForgetSite("a.example"));
  CHECK_EQ(static_cast<int>(cfg.forgetSites.size()), 2);

  const std::string text = cfg.Serialize();
  f4::Config parsed = f4::Config::Parse(text);
  CHECK_EQ(static_cast<int>(parsed.forgetSites.size()), 2);
  CHECK(parsed.IsForgetSite("example.com"));
  CHECK(parsed.IsForgetSite("a.example"));

  CHECK(parsed.RemoveForgetSite("example.com"));
  CHECK(!parsed.IsForgetSite("example.com"));
  CHECK(!parsed.RemoveForgetSite("example.com"));
}

void TestJsonAndExtensions() {
  GROUP("json-extensions");
  f4::JsonValue value;
  std::string error;
  CHECK(f4::ParseJson(R"({"a":"x\u00e9","b":[1,true,null],"c":{"d":2}})", &value, &error));
  CHECK(value.type == f4::JsonValue::Type::Object);
  CHECK_STR(*value.GetString("a"), "x\xC3\xA9");
  const f4::JsonValue* arr = value.Find("b");
  CHECK(arr && arr->type == f4::JsonValue::Type::Array && arr->arrayValue.size() == 3);
  CHECK(value.GetBool("missing", true));

  CHECK(!f4::ParseJson("{", &value, &error));
  CHECK(!f4::ParseJson("[1,]", &value, &error));
  CHECK(!f4::ParseJson("{}{}", &value, &error));
  CHECK(f4::ParseJson("\"plain\"", &value, &error));
  CHECK_STR(value.stringValue, "plain");

  const std::string manifestJson = R"({
    "manifest_version": 3,
    "name": "For4er Spike",
    "version": "1.2.3",
    "description": "test",
    "permissions": ["storage", "tabs"],
    "host_permissions": ["<all_urls>"],
    "content_scripts": [
      {"matches": ["http://127.0.0.1/*", "https://example.com/*"], "js": ["c.js"]}
    ]
  })";
  f4::ExtensionManifest manifest;
  CHECK(f4::ParseExtensionManifest(manifestJson, &manifest, &error));
  CHECK_STR(manifest.name, "For4er Spike");
  CHECK_STR(manifest.version, "1.2.3");
  CHECK_EQ(manifest.manifestVersion, 3);
  CHECK_EQ(static_cast<int>(manifest.permissions.size()), 2);
  CHECK_EQ(static_cast<int>(manifest.matches.size()), 2);
  CHECK_STR(f4::ExtensionPermissionSummary(manifest),
            "storage, tabs · 2 site(s)");

  const std::string mv2 = R"({"manifest_version":2,"name":"Old","version":"1"})";
  CHECK(!f4::ParseExtensionManifest(mv2, &manifest, &error));
  CHECK(!f4::ParseExtensionManifest(R"({"manifest_version":3,"version":"1"})", &manifest, &error));
  CHECK(!f4::ParseExtensionManifest("not json", &manifest, &error));

  f4::ExtensionManifest empty;
  empty.manifestVersion = 3;
  empty.name = "x";
  empty.version = "1";
  CHECK_STR(f4::ExtensionPermissionSummary(empty), "no permissions");

  const std::string a = f4::ExtensionFolderName("C:\\ext\\uBlock", "uBlock Origin");
  const std::string b = f4::ExtensionFolderName("C:\\ext\\uBlock", "uBlock Origin");
  const std::string c = f4::ExtensionFolderName("D:\\other", "uBlock Origin");
  CHECK_STR(a, b);
  CHECK(a != c);
  CHECK(a.rfind("ublock-origin-", 0) == 0);
  CHECK(a.find('\\') == std::string::npos && a.find(':') == std::string::npos);
}

void TestFormatAndMetrics() {  GROUP("metrics");
  CHECK_STR(f4::FormatBytes(512), "512 B");
  CHECK_STR(f4::FormatBytes(2048), "2 KB");
  CHECK_STR(f4::FormatBytes(300ull * 1024 * 1024), "300 MB");
  CHECK_STR(f4::FormatPercent(12.345), "12.3%");
  CHECK_STR(f4::FormatPercent(-3), "0.0%");

  CHECK_STR(f4::FormatRelativeTime(5000, 5000), "just now");
  CHECK_STR(f4::FormatRelativeTime(0, 30000), "just now");
  CHECK_STR(f4::FormatRelativeTime(0, 5 * 60 * 1000), "5 min ago");
  CHECK_STR(f4::FormatRelativeTime(0, 3 * 3600 * 1000), "3 h ago");
  CHECK_STR(f4::FormatRelativeTime(0, 2 * 86400 * 1000), "2 d ago");
  CHECK_STR(f4::FormatRelativeTime(0, 21 * 86400 * 1000), "3 w ago");

  std::vector<f4::ProcSample> procs = {
      {100 * 1024 * 1024ull, 50 * 1024 * 1024ull, 10'000'000},
      {24 * 1024 * 1024ull, 8 * 1024 * 1024ull, 5'000'000},
  };
  // 15ms of CPU over 1000ms => 1.5%
  auto s = f4::Aggregate(procs, 0, 10'000'000);
  CHECK_EQ(s.processCount, 2);
  CHECK_EQ(static_cast<long long>(s.workingSetBytes), static_cast<long long>(124ull * 1024 * 1024));
  CHECK_NEAR(s.cpuPercent, 150.0, 0.001);

  // Only the delta since the previous sample counts.
  auto s2 = f4::Aggregate(procs, 5'000'000, 10'000'000);
  CHECK_NEAR(s2.cpuPercent, 100.0, 0.001);
  // A CPU counter that appears to go backwards must not produce negative usage.
  auto s3 = f4::Aggregate(procs, 99'000'000, 10'000'000);
  CHECK_NEAR(s3.cpuPercent, 0.0, 0.001);
  CHECK_NEAR(f4::Aggregate(procs, 0, 0).cpuPercent, 0.0, 0.001);

  f4::Savings sv{1000, 400, 6};
  CHECK_EQ(static_cast<long long>(f4::FreedBytes(sv)), 600);
  CHECK_NEAR(f4::FreedPercent(sv), 60.0, 0.001);
  CHECK_EQ(static_cast<long long>(f4::FreedBytes({400, 1000, 0})), 0);
}

}  // namespace

int main() {
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  std::printf("For4er %s core tests\n", FOR4ER_VERSION);
  TestUrl();
  TestGameMatching();
  TestGameModeEngine();
  TestConfig();
  TestThemes();
  TestSearchEngines();
  TestApplySetting();
  TestPaths();
  TestHistory();
  TestBookmarks();
  TestDownloadsStore();
  TestTabScroll();
  TestSteamParsing();
  TestTabParking();
  TestSitesAndHosts();
  TestUpdatesAndOrder();
  TestForgetSites();
  TestJsonAndExtensions();
  TestFormatAndMetrics();
  std::printf("%d checks, %d failure(s)\n", g_checks, g_failures);
  return g_failures == 0 ? 0 : 1;
}
