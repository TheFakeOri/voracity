#pragma once
#include "match_stats.h"
#include "pages.h"
#include "stage.h"
namespace vor {
// How well the bot plays, in the order of BotLevel.
struct Level { const char *name, *note; };
inline constexpr Level kLevels[] = {{"Easy", "Slow to react, misses a lot and rarely dodges"}, {"Normal", "Reacts like a person, dodges about half of what it sees"},
                                    {"Hard", "Quick eyes and a steady aim, uses every ability and sees every trap"}, {"Brutal", "Reacts at once, hardly misses and dodges almost everything"}};
// What a match is going to be.
struct MatchPlan { int me = 0, rival = 1, rounds = 3, level = 1; bool training = false, draft = false, camps = true; };      // draft: before each round everybody chooses one of a few items, instead of buying them. camps: with wild creatures

// The screens around the fights: title, main menu, choosing fighters, the two facing each other while their models load, and the results.
class Front {
public:
  enum class Ask { None, Fight, Online, Lobby, Quit };        // Fight: with plan()
  static constexpr int kRounds[] = {1, 2, 3, 5, 7};
  Front(Content&, const Roster&, Settings&, Stage&);
  bool open() const { return screen_ != Screen::Closed; }
  void title();
  void menu();
  void choose();                                // fighters again, for the same kind of match
  void rematch();
  void results(const MatchReport&);
  void close() { screen_ = Screen::Closed; }
  Ask update(const InputLayer&, glm::vec2 pointer, glm::vec2 screen, float dt, bool lobbyWaits);
  void draw(FrameScene&, glm::vec2 screen) const;
  const char* sound() const { return sound_; }
  MatchPlan plan;
private:
  enum class Screen { Closed, Title, Main, Fighter, Rival, Versus, Results, Settings };
  struct Button { int id; Box box; std::string text, note; bool enabled = true; };
  void go(Screen);
  void look(int index);                         // at a fighter of the roster, or the die behind the last one
  void random();
  Ask press(int id);
  int failed() const { for (const int i : {plan.me, plan.rival}) if (content_.state(i) == Content::Ready::Failed) return i; return -1; }      // whose models could not be loaded
  Ask confirm();                                // the fighter that is shown, and on to the next screen
  std::vector<Button> buttons(const Ui&) const;
  Box forward(const Ui&) const;                 // the large button that leads on
  std::vector<Box> cards(const Ui&) const;      // one for every fighter, then the die
  float wordsEnd() const;                       // where the words about the one that is shown end
  std::vector<Box> moves(const Ui&) const;
  const RosterEntry& shown() const { return roster_.list[size_t(shown_)]; }
  float in(float after, float takes = .45f) const { return ease((age_ - after) / takes); }     // how far something has come in
  void drawTitle(Ui&) const;
  void drawMain(Ui&) const;
  void drawChoice(Ui&) const;
  void drawCard(Ui&, int index, Box) const;
  void drawFighter(Ui&) const;                  // the column about the one that is shown
  void drawVersus(Ui&) const;
  void drawResults(Ui&) const;
  void drawDuel(Ui&) const;                     // the two side by side
  void drawTable(Ui&) const;                    // everybody, when there were more

  Content& content_;
  const Roster& roster_;
  Settings& settings_;
  Stage& stage_;
  Random random_;
  Screen screen_ = Screen::Closed;
  Focus focus_;
  SettingsPage settingsPage_;
  MatchReport report_;
  const char* sound_ = nullptr;
  int shown_ = 0, want_ = -1;                   // want_: under the pointer, but not for long enough yet
  bool die_ = false, lobbyWaits_ = false;
  float age_ = 0, wait_ = 0, veil_ = 1, leaving_ = -1, time_ = 0;       // veil_: black over everything; leaving_: counts up before a fight
  glm::vec2 dragged_{0}, pointer_{-1};
  bool keyed_ = false;                          // the focus was moved with the keys, so it counts instead of the pointer
  bool dragging_ = false;
};
void drawWordmark(Ui&, glm::vec2 centre, float size, float in = 1);
}
