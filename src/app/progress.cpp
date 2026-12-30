#include "progress.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
namespace vor {
namespace { std::filesystem::path pathOf(const std::string& s) { return std::filesystem::path(std::u8string(s.begin(), s.end())); } }

bool Mastery::load(const std::string& file, const std::vector<CharacterDef>& defs, std::string& error) {
  dyes.clear(), titles_.clear(), challenges_.assign(defs.size(), {});
  try {
    const jsonio::Json all = jsonio::readFile(file);
    for (const auto& j : all.at("colors")) dyes.push_back({j.at("level").get<int>(), j.at("name").get<std::string>(), {j.at("color").at(0).get<float>(), j.at("color").at(1).get<float>(), j.at("color").at(2).get<float>()}});
    for (const auto& j : all.at("titles")) titles_.emplace_back(j.at("level").get<int>(), j.at("title").get<std::string>());
    for (const auto& [id, list] : all.at("challenges").items()) {
      const auto d = std::find_if(defs.begin(), defs.end(), [&](const CharacterDef& c) { return c.id == id; });
      if (d == defs.end()) throw std::runtime_error("there is no character " + id);
      for (const auto& j : list) {
        Challenge c;
        c.id = j.at("id").get<std::string>(), c.text = j.at("text").get<std::string>(), c.title = j.at("title").get<std::string>();
        if (j.contains("win")) c.wins = j.value("level", 0), c.count = j["win"].get<float>();
        else c.step = readStep(j), c.count = c.step.count;
        challenges_[size_t(d - defs.begin())].push_back(std::move(c));
      }
    }
  } catch (const std::exception& e) { error = e.what(), dyes.clear(), titles_.clear(), challenges_.assign(defs.size(), {}); return false; }
  return true;
}
int Mastery::levelOf(int points, float* part) {
  int level = 1;
  while (level < kLevels && points >= cost(level)) points -= cost(level++);
  if (part) *part = level >= kLevels ? 1.f : float(points) / float(cost(level));
  return level;
}
std::string Mastery::title(int def, int title) const {
  if (title <= 0) return "";
  if (size_t(title) <= titles_.size()) return titles_[size_t(title) - 1].second;
  const std::vector<Challenge>& own = challenges(def);
  const size_t at = size_t(title) - titles_.size() - 1;
  return at < own.size() ? own[at].title : "";
}

const Progress::One& Progress::of(int def) const { static const One none; const auto it = all_.find(def); return it == all_.end() ? none : it->second; }
bool Progress::owns(int def, int title) const {
  if (title <= 0) return title == 0;
  if (size_t(title) <= mastery.common().size()) return level(def) >= mastery.common()[size_t(title) - 1].first;
  const std::vector<Challenge>& own = mastery.challenges(def);
  const size_t at = size_t(title) - mastery.common().size() - 1;
  return at < own.size() && got(def, own[at]) >= own[at].count;
}
void Progress::wear(int def, Look look) {
  if (!dyed(def, look.dye)) look.dye = 0;
  if (!owns(def, look.title)) look.title = 0;
  if (look == of(def).look) return;
  edit(def).look = look, save();
}
void Progress::open(const std::string& file, const std::vector<CharacterDef>& defs) {
  file_ = file, all_.clear(), ids_.clear();
  for (const CharacterDef& d : defs) ids_.push_back(d.id);
  if (file.empty()) return;
  std::ifstream in(pathOf(file));
  const jsonio::Json j = jsonio::Json::parse(in, nullptr, false);
  if (!j.is_object()) return;
  const auto number = [](const jsonio::Json& o, const char* key) { const auto it = o.find(key); return it != o.end() && it->is_number() ? std::clamp(it->get<double>(), 0., 1e7) : 0.; };
  const auto flag = [](const jsonio::Json& o, const char* key) { const auto it = o.find(key); return it != o.end() && it->is_boolean() && it->get<bool>(); };
  for (size_t d = 0; d < ids_.size(); ++d) {
    const auto it = j.find(ids_[d]);
    if (it == j.end() || !it->is_object()) continue;
    One one;
    one.points = int(number(*it, "points")), one.matches = int(number(*it, "matches")), one.wins = int(number(*it, "wins")), one.practised = flag(*it, "practised"), one.met = flag(*it, "met"), one.run = int(std::min(number(*it, "gauntlet"), 8.));
    if (const auto done = it->find("challenges"); done != it->end() && done->is_object()) for (const Challenge& c : mastery.challenges(int(d))) one.done[c.id] = float(number(*done, c.id.c_str()));
    const Look look{uint8_t(std::min(number(*it, "color"), 255.)), uint8_t(std::min(number(*it, "title"), 255.))};
    all_[int(d)] = one;
    if (dyed(int(d), look.dye)) all_[int(d)].look.dye = look.dye;
    if (owns(int(d), look.title)) all_[int(d)].look.title = look.title;
  }
  // No fighter is called that.
  if (const auto it = j.find("career"); it != j.end() && it->is_object()) {
    streak_ = int(number(*it, "streak")), longest_ = std::max(streak_, int(number(*it, "longest")));
    const auto who = [&](const jsonio::Json& o, const char* key) { const auto id = o.find(key); return id != o.end() && id->is_string() ? int(std::find(ids_.begin(), ids_.end(), id->get<std::string>()) - ids_.begin()) : int(ids_.size()); };
    if (const auto list = it->find("matches"); list != it->end() && list->is_array()) for (const jsonio::Json& o : *list) {
      if (!o.is_object()) continue;
      Past p;
      p.me = who(o, "me"), p.rival = who(o, "against");
      if (p.me >= int(ids_.size())) continue;
      if (p.rival >= int(ids_.size())) p.rival = -1;
      p.fighters = std::clamp(int(number(o, "fighters")), 2, 6), p.map = int(number(o, "map")), p.level = std::min(3, int(number(o, "level"))), p.mine = int(number(o, "rounds")), p.theirs = int(number(o, "lost")), p.place = std::clamp(int(number(o, "place")), 1, 6);
      p.won = flag(o, "won"), p.online = flag(o, "online"), p.teams = flag(o, "teams"), p.run = flag(o, "gauntlet"), p.seconds = float(number(o, "seconds")), p.dealt = float(number(o, "damage"));
      if (const auto at = o.find("at"); at != o.end() && at->is_number_integer()) p.at = at->get<long long>();
      if (p.rival >= 0 || p.fighters > 2) past_.push_back(p);
    }
    if (past_.size() > kPast) past_.erase(past_.begin(), past_.end() - std::ptrdiff_t(kPast));
  }
}
bool Progress::ran(int def, int beaten) {
  One& one = edit(def);
  const bool best = beaten > one.run;
  one.run = std::max(one.run, beaten);
  save();
  return best;
}
void Progress::save() {
  if (file_.empty()) return;
  jsonio::Json j = jsonio::Json::object();
  for (const auto& [def, one] : all_) {
    jsonio::Json done = jsonio::Json::object();
    for (const auto& [id, n] : one.done) if (n > 0) done[id] = n;
    j[ids_[size_t(def)]] = {{"points", one.points}, {"matches", one.matches}, {"wins", one.wins}, {"practised", one.practised}, {"met", one.met}, {"color", one.look.dye}, {"title", one.look.title}, {"gauntlet", one.run}, {"challenges", done}};
  }
  jsonio::Json list = jsonio::Json::array();
  for (const Past& p : past_) {
    jsonio::Json o = {{"me", ids_[size_t(p.me)]}, {"fighters", p.fighters}, {"map", p.map}, {"level", p.level}, {"rounds", p.mine}, {"lost", p.theirs}, {"place", p.place}, {"won", p.won}, {"online", p.online}, {"teams", p.teams}, {"gauntlet", p.run}, {"seconds", std::round(p.seconds)}, {"damage", std::round(p.dealt)}, {"at", p.at}};
    if (p.rival >= 0) o["against"] = ids_[size_t(p.rival)];
    list.push_back(std::move(o));
  }
  j["career"] = {{"streak", streak_}, {"longest", longest_}, {"matches", std::move(list)}};
  // First next to it: whoever pulls the plug in the middle of this loses nothing.
  const std::filesystem::path to = pathOf(file_), first = pathOf(file_ + ".new");
  { std::ofstream out(first); out << j.dump(2) << '\n'; if (!out.flush()) return; }
  std::error_code bad;
  std::filesystem::rename(first, to, bad);
}
void Progress::event(const World& w, const Event& e, int me) {
  if (me < 0 || size_t(me) >= w.fighters().size()) return;
  const int def = w.fighters()[size_t(me)].self;
  for (const Challenge& c : mastery.challenges(def)) {
    if (c.wins >= 0) continue;
    const float more = c.step.counts(w, e, me);
    if (more <= 0) continue;
    float& got = edit(def).done[c.id];
    if (got < c.count && got + more >= c.count) fresh_.emplace_back(def, c.id), edit(def).points += Mastery::kChallenge;
    got = std::min(c.count, got + more);
  }
}
Progress::Gain Progress::finish(const MatchReport& r, int level, int map, bool run) {
  Gain g;
  if (r.sides.empty() || r.rounds.empty()) return g;
  const MatchReport::Side& own = r.sides.front();
  One& one = edit(own.def);
  g.def = own.def, g.before = one.points;
  for (const auto& [def, id] : fresh_) if (def == own.def) g.before -= Mastery::kChallenge;
  const int before = Mastery::levelOf(g.before);
  const bool won = r.won();
  ++one.matches, one.wins += won;
  streak_ = won ? streak_ + 1 : 0, longest_ = std::max(longest_, streak_);
  {
    Past p;
    p.me = own.def, p.rival = r.crowd() ? -1 : r.sides[1].def, p.fighters = int(r.sides.size()), p.map = map, p.level = std::clamp(level, 0, 3), p.mine = own.score, p.place = r.place(own);
    for (const MatchReport::Side& s : r.sides) if (s.team != own.team) p.theirs = std::max(p.theirs, s.score);
    p.won = won, p.online = r.online, p.teams = r.teams(), p.run = run, p.seconds = r.seconds, p.dealt = own.dealt;
    p.at = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    past_.push_back(p);
    if (past_.size() > kPast) past_.erase(past_.begin());
  }
  for (const Challenge& c : mastery.challenges(own.def)) {
    if (c.wins < 0 || !won || !(r.online || level >= c.wins)) continue;
    float& got = one.done[c.id];
    if (got < c.count && got + 1 >= c.count) fresh_.emplace_back(own.def, c.id), one.points += Mastery::kChallenge;
    got = std::min(c.count, got + 1);
  }
  int rounds = 0;
  for (const MatchReport::Round& round : r.rounds) rounds += r.own(round.team);
  constexpr float kFor[] = {.7f, 1, 1.3f, 1.6f};               // by the level of the bots
  one.points += int(std::lround((10 * float(r.rounds.size()) + 15 * float(rounds) + 25 * float(won) + std::min(10.f * float(r.rounds.size()), own.dealt / 20)) * (r.online ? 1.4f : kFor[size_t(std::clamp(level, 0, 3))])));
  g.points = one.points - g.before;
  for (const auto& [def, id] : fresh_)
    for (const Challenge& c : mastery.challenges(def)) if (def == own.def && c.id == id) g.news.push_back("Challenge done: " + c.text), g.news.push_back("New title: " + c.title);
  const int after = Mastery::levelOf(one.points);
  for (const Dye& d : mastery.dyes) if (d.level > before && d.level <= after) g.news.push_back("New colour: " + d.name);
  for (const auto& [from, title] : mastery.common()) if (from > before && from <= after) g.news.push_back("New title: " + title);
  fresh_.clear();
  save();
  return g;
}
}
