#pragma once
#include <array>
#include "match_stats.h"
#include "pages.h"
#include "progress.h"
#include "stage.h"
namespace vor {
// How well the bot plays, in the order of BotLevel.
struct Level { const char *name, *note; };
inline constexpr Level kLevels[] = {{"Easy", "Slow to react, misses a lot and rarely dodges"}, {"Normal", "Reacts like a person, dodges about half of what it sees"},
                                    {"Hard", "Quick eyes and a steady aim, uses every ability and sees every trap"}, {"Brutal", "Reacts at once, hardly misses and dodges almost everything"}};
// Who fights whom against bots: `sides` of `each` fighters.
struct Mode { const char* name; int each, sides; int fighters() const { return each * sides; } bool teams() const { return each > 1; } };
inline constexpr Mode kModes[] = {{"Duel", 1, 2}, {"Free for all, 3", 1, 3}, {"Free for all, 4", 1, 4}, {"Free for all, 5", 1, 5}, {"Free for all, 6", 1, 6}, {"2 against 2", 2, 2}, {"3 against 3", 3, 2}};
// What a match is going to be.
struct MatchPlan { int me = 0, rival = 1, rounds = 3, level = 1; bool training = false, draft = false, camps = true;
  int kind = 0, map = 0;                        // kind: of kModes; map: of Content::arenas
  std::array<int, 4> more{-1, -1, -1, -1};      // who else comes, after the rival. In teams first the opponents, then the player's own
  bool run = false;                             // a fight of the gauntlet: one round against one bot, with the items of the fights before it
  int stage = 1;                                // the how manyeth
  std::array<uint8_t, kItems> items{}, imbued{};      // as in Fighter
  std::array<float, kFusions> quests{};
  bool practice = false;                        // training with somebody who says what to do
  int yard = 0;                                 // the map for that: a small one, where the dummy stands close by
  int place() const { return practice ? yard : training ? 0 : map; }
  const Mode& mode() const { return kModes[training || run ? 0 : kind]; }
  bool crowd() const { return mode().fighters() > 2; }
  int seat(int i) const { return i == 0 ? me : i == 1 ? rival : more[size_t(i - 2)]; }
  int team(int i) const { const Mode& m = mode(); return !m.teams() ? i : i > 0 && i <= m.each ? 1 : 0; }
};      // draft: before each round everybody chooses one of a few items, instead of buying them. camps: with wild creatures

// Eight opponents one after another, each better than the last. Whatever is drafted before a fight is kept for all that follow; a lost one costs a life, and is fought again.
struct Gauntlet {
  static constexpr int kFights = 8, kLives = 3;
  bool on = false;                              // under way; it waits while the player does something else
  int me = 0, level = 1, stage = 1, lives = kLives;      // level: of the bots in the middle of it
  std::array<int, kFights> foes{};
  std::array<uint8_t, kItems> items{}, imbued{};
  std::array<float, kFusions> quests{};
  enum class Last { None, Won, Lost, Left } last = Last::None;
  bool best = false;                            // it is over, and nobody came further with this fighter
  int beaten() const { return stage - 1; }
  bool done() const { return stage > kFights; }
  int levelOf(int fight) const { return std::clamp(level + (fight <= 3 ? -1 : fight <= 6 ? 0 : 1), 0, 3); }
};

// The screens around the fights: title, main menu, choosing fighters, the two facing each other while their models load, the results, the gauntlet and the career.
class Front {
public:
  enum class Ask { None, Fight, Online, Lobby, Quit };        // Fight: with plan()
  static constexpr int kRounds[] = {1, 2, 3, 5, 7};
  Front(Content&, const Roster&, Settings&, Stage&, Progress&);
  bool open() const { return screen_ != Screen::Closed; }
  void title();
  void menu();
  void choose();                                // fighters again, for the same kind of match
  void rematch();
  void against();                               // on to the choice of an opponent, after a practice
  void results(const MatchReport&, Progress::Gain);
  MatchPlan fight() const;                      // what Ask::Fight is about
  void fought(const MatchReport&, bool won, Progress::Gain, const Fighter&);      // a fight of the gauntlet is over; with whatever the player carries
  void settle();                                // finds somebody for every place in a larger match that was left to chance
  void invite(int def) { wanted_[0] = def; }                       // the first of several opponents, too
  void repeat(uint32_t seed) { random_ = Random(seed); }        // the same ones every time
  void close() { screen_ = Screen::Closed; }
  Ask update(const InputLayer&, glm::vec2 pointer, glm::vec2 screen, float dt, bool lobbyWaits);
  void draw(FrameScene&, glm::vec2 screen) const;
  const char* sound() const { return sound_; }
  const std::string& chose() const { return chose_; }      // the id of the fighter that the player has just taken, for its sound
  std::string theme() const;                    // whose music fits what is shown: the fighter that is looked at, the winner, or nobody in particular
  bool titled() const { return screen_ == Screen::Title; }
  MatchPlan plan;
private:
  enum class Screen { Closed, Title, Main, Fighter, Rival, Versus, Results, Settings, Run, Career };
  struct Button { int id; Box box; std::string text, note; bool enabled = true; };
  glm::vec3 mine(int def) const { return progress_.mastery.color(progress_.look(def).dye); }      // the colour the player has chosen for somebody
  void go(Screen);
  void look(int index);                         // at a fighter of the roster, or the die behind the last one
  void next();
  void random();
  Ask press(int id);
  int failed() const { for (int i = 0; i < plan.mode().fighters(); ++i) if (content_.state(plan.seat(i)) == Content::Ready::Failed) return plan.seat(i); return -1; }      // whose models could not be loaded
  int late() const { for (int i = 0; i < plan.mode().fighters(); ++i) if (!content_.ready(plan.seat(i))) return plan.seat(i); return -1; }      // who still loads
  bool several() const { return screen_ == Screen::Rival && plan.crowd(); }     // choosing more than one
  void fill(int seat);                          // goes to one of these places
  Box place(const Ui&, int seat) const;
  std::string whose(int seat) const;
  std::vector<std::pair<int, float>> row(const Ui&) const;      // everybody next to each other before a fight: the seat, and how far to the right of the middle
  void setMode(int);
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
  void drawMastery(Ui&) const;                  // instead of the words and abilities: levels, colours, titles and challenges
  void drawOffer(Ui&) const;                    // the question whether to practise first
  void drawGain(Ui&) const;
  void drawTop(Ui&, const std::string& name, const std::string& title) const;
  void drawPlaces(Ui&) const;
  void drawVersus(Ui&) const;
  void drawRow(Ui&) const;
  void drawResults(Ui&) const;
  void drawDetails(Ui&) const;                  // what did the damage, instead of the numbers
  void drawRun(Ui&) const;
  void runButtons(Ui&) const;
  void drawCareer(Ui&) const;
  std::string botName() const { return std::string(kLevels[plan.run ? run_.levelOf(run_.stage) : plan.level].name) + " bot"; }
  void drawDuel(Ui&) const;                     // the two side by side
  void drawTable(Ui&) const;                    // everybody, when there were more

  Content& content_;
  const Roster& roster_;
  Settings& settings_;
  Stage& stage_;
  Progress& progress_;
  Progress::Gain gain_;
  bool mastery_ = false, offer_ = false, details_ = false, sure_ = false;     // sure_: "Give up" has been pressed once
  Gauntlet run_;
  int fought_ = 1;                              // the level of the bots in the match that the results are about
  Random random_;
  Screen screen_ = Screen::Closed;
  Focus focus_;
  SettingsPage settingsPage_;
  MatchReport report_;
  void tally(float before);                     // what is heard while the points are counted
  const char* sound_ = nullptr;
  std::string chose_;
  int shown_ = 0, want_ = -1;                   // want_: under the pointer, but not for long enough yet
  std::array<int, 5> wanted_{-1, -1, -1, -1, -1};  // who should come when there are several, from seat 1 on; -1 = anybody
  int seat_ = 1;                                // which of them is being chosen
  bool die_ = false, lobbyWaits_ = false;
  float age_ = 0, wait_ = 0, veil_ = 1, leaving_ = -1, time_ = 0;       // veil_: black over everything; leaving_: counts up before a fight
  glm::vec2 dragged_{0}, pointer_{-1};
  bool keyed_ = false;                          // the focus was moved with the keys, so it counts instead of the pointer
  bool dragging_ = false;
};
void drawWordmark(Ui&, glm::vec2 centre, float size, float in = 1);
}
