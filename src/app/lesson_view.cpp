#include <algorithm>
#include <utility>
#include "game.h"
#include "mathx.h"
#include "roster.h"
#include "sounds.h"
#include "ui.h"
// The practice on the screen: what to do now, how far it has got, and why it is worth doing.
namespace vor {
using namespace tone;
namespace {
struct Piece { std::string text; bool key = false, joined = false; };      // joined: right after the one before, without a space
std::vector<std::string> keysFor(const std::string& name, const CharacterDef& d) {
  const bool eyes = d.eyes.exists();
  if (name == "go") return {controllerPrompts() ? "N" : "=Enter"};      // the menu, whose first choices are the next step and a real match
  if (name == "move") return {"WASD"};
  if (name == "attack") return {"LMB"};
  if (name == "skill") return {keyOf(d, Skill)};
  if (name == "skill2") return {keyOf(d, Skill2)};
  if (name == "skill3") return {keyOf(d, Skill3)};
  if (name == "ult") return {keyOf(d, Ult)};
  if (name == "dash") return {keyOf(d, Dash)};
  if (name == "second") return {eyes ? "Sights" : "RMB"};
  if (name == "card") return {"G"};
  if (name == "camera") return {controllerPrompts() ? "G" : "T"};
  if (name == "guns") return controllerPrompts() ? std::vector<std::string>{"Wheel"} : std::vector<std::string>{"1", "2", "3", "4"};
  return {"Wheel"};
}
std::vector<Piece> pieces(const std::string& say, const CharacterDef& d) {
  std::vector<Piece> out;
  std::string word;
  bool joined = false;
  const auto close = [&] { if (!word.empty()) out.push_back({std::exchange(word, {}), false, joined}); };
  for (size_t i = 0; i < say.size(); ++i) {
    if (say[i] == ' ') close(), joined = false;
    else if (say[i] == '{') {
      close();
      const size_t end = say.find('}', i);
      if (end == std::string::npos) break;
      for (const std::string& k : keysFor(say.substr(i + 1, end - i - 1), d)) out.push_back({k, true, false});
      i = end, joined = true;
    } else word += say[i];
  }
  close();
  return out;
}
// A text with keys in it, in the middle around x. Returns how tall it was.
float spoken(Ui& ui, float x, float y, float most, const std::string& say, const Letters& l, const CharacterDef& d, bool draw = true) {
  const float gap = l.size * .28f, line = l.size * 1.5f, key = l.size * 1.12f;
  const std::vector<Piece> all = pieces(say, d);
  const auto wide = [&](const Piece& p) { return p.key ? Ui::keyWidth(p.text, key) : Ui::width(p.text, l); };
  std::vector<std::vector<size_t>> lines{{}};
  std::vector<float> widths{0};
  for (size_t i = 0; i < all.size(); ++i) {
    const float w = wide(all[i]) + (lines.back().empty() ? 0 : all[i].joined ? 2 : gap);
    if (widths.back() + w > most && !lines.back().empty() && !all[i].joined) lines.push_back({i}), widths.push_back(wide(all[i]));
    else lines.back().push_back(i), widths.back() += w;
  }
  for (size_t n = 0; n < lines.size() && draw; ++n) {
    float at = x - widths[n] / 2;
    const float mid = y + line * (float(n) + .5f);
    for (size_t i : lines[n]) {
      if (i != lines[n].front()) at += all[i].joined ? 2 : gap;
      if (all[i].key) at += ui.key({at, mid}, all[i].text, key);
      else at += ui.text({at, mid}, all[i].text, l);
    }
  }
  return line * float(lines.size());
}
}

void Game::practise(const Lessons& lessons) { lessons_ = &lessons, lesson_.begin(lessons.of(character_)); }

void Game::lesson(FrameScene& scene, glm::vec2 screen) const {
  if (!lesson_.on() || shopping() || !offline_) return;
  Ui ui(scene, screen, uiScale(screen));
  const CharacterDef& d = world_->def(me().self);
  const bool done = lesson_.done();
  constexpr float kWide = 660, kMost = kWide - 60;
  const Letters say{24, kBone, kNarrow, .03f, 0, 0}, why{16.5f, kDim, kPlain, 0, 0, 0};
  const std::string what = done ? "That is all of " + d.name + ". Press {go} to choose an opponent, or go on trying things." : lesson_.now().say, reason = done ? "" : lesson_.now().why;
  const float cx = ui.room.x / 2, top = 18, head = 40, tall = spoken(ui, cx, 0, kMost, what, say, d, false), more = reason.empty() ? 0 : spoken(ui, cx, 0, kMost, reason, why, d, false);
  const Box b{{cx - kWide / 2, top}, {kWide, head + tall + more + 26}};
  ui.layer();
  ui.soft(b, {0, 0, 0, .45f}, 16, 3), ui.rect(b, with(kInk, .90f), 3), ui.frame(b, with(kBrass, .45f), 1, 3);
  ui.text({b.pos.x + 24, top + 22}, "PRACTICE", {17, kBrass, kNarrow, .22f, 0, 0});
  if (!done && !controllerPrompts()) ui.text({b.pos.x + 142 + ui.key({b.pos.x + 134, top + 22}, "=Enter", 19, .7f), top + 22}, "Skip this step", {15, kDim, kNarrow, .03f, 0, 0});
  // One mark for each step.
  const float gap = 22, from = b.right() - 26 - gap * float(lesson_.size() - 1);
  for (size_t i = 0; i < lesson_.size(); ++i) {
    const glm::vec2 at(from + gap * float(i), top + 22);
    const bool past = i < lesson_.at(), now = i == lesson_.at();
    const float fresh = i + 1 == lesson_.at() ? saturate(1 - lesson_.since() / .5f) : 0.f;
    ui.sign(Sign::Disc, at, 5 + 5 * fresh, past ? kGlow : with(kBone, now ? .55f : .20f));
    if (now && lesson_.part() > 0) ui.wedge({at - 5.f, {10, 10}}, kGlow, lesson_.part(), 5);
  }
  const float in = ease(lesson_.since() / .3f);
  ui.alpha = in;
  spoken(ui, cx, top + head - 4 + 8 * (1 - in), kMost, what, say, d);
  if (!reason.empty()) spoken(ui, cx, top + head + tall + 2, kMost, reason, why, d);
  if (!done && lesson_.now().count > 1 && lesson_.now().what != LessonStep::What::Walk)
    ui.text({b.right() - 22, b.bottom() - 16}, std::to_string(int(lesson_.got())) + " / " + std::to_string(int(lesson_.now().count)), {17, kGlow, kNarrow, .04f, 2, 0});
  ui.alpha = 1;
}
}
