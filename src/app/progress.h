#pragma once
#include <map>
#include <string>
#include <vector>
#include "lesson.h"
#include "match_stats.h"
namespace vor {
// How far the player has come with each fighter: points from real matches, levels, challenges, and the colours and titles that come with them.
// None of it makes a fighter any stronger. What there is to earn is in assets/ui/mastery.json, what has been earned in progress.json next to the settings.
struct Challenge { std::string id, text, title; LessonStep step; float count = 1; int wins = -1; };      // wins: counts won matches instead, against bots of at least this level or against people
struct Dye { int level = 1; std::string name; glm::vec3 color{0}; };
struct Look { uint8_t dye = 0, title = 0; bool operator==(const Look&) const = default; };               // what others see of it; 0 = none. As in Mastery, counted from 1
class Mastery {
public:
  static constexpr int kLevels = 10;
  static constexpr int kChallenge = 150;         // points for one
  bool load(const std::string& file, const std::vector<CharacterDef>&, std::string& error);
  static int cost(int level) { return 80 + 40 * level; }        // points from this level to the next one
  static int levelOf(int points, float* part = nullptr);        // part: 0..1 of the way to the next
  const std::vector<Challenge>& challenges(int def) const { static const std::vector<Challenge> none; return def >= 0 && size_t(def) < challenges_.size() ? challenges_[size_t(def)] : none; }
  std::string title(int def, int title) const;   // "" if there is none
  int titles(int def) const { return int(titles_.size() + challenges(def).size()); }
  glm::vec3 color(int dye) const { return dye > 0 && size_t(dye) <= dyes.size() ? dyes[size_t(dye) - 1].color : glm::vec3(0); }
  std::vector<Dye> dyes;
  const std::vector<std::pair<int, std::string>>& common() const { return titles_; }      // those that come with a level
private:
  std::vector<std::pair<int, std::string>> titles_;
  std::vector<std::vector<Challenge>> challenges_;              // by character
};
class Progress {
public:
  struct One { int points = 0, matches = 0, wins = 0; bool practised = false, met = false; int run = 0; std::map<std::string, float> done; Look look; };      // met: the practice has been offered
  // One match that is over, for the career. The newest comes last.
  struct Past { int me = -1, rival = -1, fighters = 2, map = 0, level = 1, mine = 0, theirs = 0, place = 1; bool won = false, online = false, teams = false, run = false; float seconds = 0, dealt = 0; long long at = 0; };   // rival: in a duel; level: of the bots; run: part of a gauntlet; at: seconds since 1970
  static constexpr size_t kPast = 60;
  const std::vector<Past>& past() const { return past_; }
  int streak() const { return streak_; }         // matches won in a row until now
  int longest() const { return longest_; }
  int run(int def) const { return of(def).run; } // the most opponents beaten in one gauntlet
  bool ran(int def, int beaten);                 // a gauntlet is over. True for a new best
  // What a match has brought.
  struct Gain { int def = -1, points = 0, before = 0; std::vector<std::string> news; };         // before: the points until then
  explicit Progress(const Mastery& m) : mastery(m) {}
  void open(const std::string& file, const std::vector<CharacterDef>&);      // "" = nothing is kept
  void save();
  bool kept() const { return !file_.empty(); }
  const One& of(int def) const;
  int level(int def) const { return Mastery::levelOf(of(def).points); }
  float got(int def, const Challenge& c) const { const auto& d = of(def).done; const auto it = d.find(c.id); return it == d.end() ? 0.f : it->second; }
  bool owns(int def, int title) const;           // may it be shown
  bool dyed(int def, int dye) const { return dye == 0 || (dye > 0 && size_t(dye) <= mastery.dyes.size() && level(def) >= mastery.dyes[size_t(dye) - 1].level); }
  Look look(int def) const { return of(def).look; }
  void wear(int def, Look);                      // what isn't earned is left out
  void practised(int def) { edit(def).practised = edit(def).met = true, save(); }
  void met(int def) { edit(def).met = true, save(); }
  void event(const World&, const Event&, int me);               // of a real match
  Gain finish(const MatchReport&, int level, int map = 0, bool run = false);      // level: of the bots; run: in a gauntlet
  const Mastery& mastery;
private:
  One& edit(int def) { return all_[def]; }
  std::map<int, One> all_;                       // by character
  std::vector<Past> past_;
  int streak_ = 0, longest_ = 0;
  std::vector<std::string> ids_;
  std::string file_;
  std::vector<std::pair<int, std::string>> fresh_;      // challenges done since the last results, by character
};
}
