#include "game.h"
#include <algorithm>
#include <cmath>
#include "sounds.h"
namespace vor {
namespace {
constexpr float kAfter = .75f;                             // seconds of the fight that are shown after the last blow
constexpr float kSlow = .40f, kSlowFrom = .26f, kSlowTo = .34f;      // around it time runs slower
}

Game::Game(Content& content, const Roster& roster, Sounds* sounds) : content_(content), roster_(roster), sounds_(sounds), heard_(sounds), versusBot_(true), log_(false), seed_(0) {}

// Whether the last blow is worth another look: from the side of whoever struck it, unless that was the player anyway. The last one of a match always is.
int Game::striker() const {
  if (world_->phase() != Phase::RoundOver || training() || replaying()) return -1;
  const auto& all = world_->fighters();
  int by = blow_;
  if (by >= 0 && all[size_t(by)].brain == Brain::Creature) by = all[size_t(by)].owner;
  if (by < 0 || all[size_t(by)].brain == Brain::Creature || (by == me_ && !world_->matchOver())) return -1;
  return by;
}
bool Game::rerun() {
  if (world_->phase() != Phase::RoundOver || again_ == world_->round() || world_->phaseTime() < net::Tape::kWait) return false;
  again_ = world_->round();
  return world_->phaseTime() < net::Tape::kWait + .5f && striker() >= 0;
}

bool Game::replay(const Game& of) {
  auto start = std::make_unique<World>(of.world());
  int step = 0;
  decided_ = (of.match_ ? of.match_->steps() : of.tape_.steps()) - int(std::lround(of.world().phaseTime() / World::kStep));
  const int by = of.striker();
  if (by < 0 || !of.tape_.from(decided_, *start, step)) return false;
  offline_ = std::move(start), world_ = offline_.get(), shown_ = &of.tape_, played_ = step;
  me_ = by, home_ = of.me_, rounds_ = world_->roundsToWin();
  mode_ = of.mode_, worn_ = of.worn_;
  mode_.names.resize(std::max(mode_.names.size(), size_t(of.fighting_)));
  if (!of.mode_.online && !mode_.names.empty()) mode_.names[0] = content_.defs[size_t(world_->fighters()[0].self)].name;
  mode_.replay = by == of.me_ ? "Your last blow" : "Seen by " + content_.defs[size_t(world_->fighters()[size_t(by)].self)].name + (of.mode_.online && size_t(by) < of.mode_.names.size() ? ", " + of.mode_.names[size_t(by)] : "");
  zoom_ = of.zoom_, aspect_ = of.aspect_, over_ = false, owed_ = 0;
  camera_ = of.camera_;
  begin();
  for (FighterView& v : views_) v.appear = 1;
  follow();
  return true;
}
// What the player of this fighter did shows in the picture as well: where it aimed, and the abilities it held ready.
void Game::follow() {
  const Fighter& f = me();
  input_ = {};
  input_.aim = f.pos + dirOf(f.facing) * 5.f;
  if (const Input* in = shown_->pressed(played_, me_); in && f.brain == Brain::Human) input_ = *in;
  aim_ = input_.aim;
  if (world_->def(f.def).eyes.exists()) eyes_.face(f.facing, f.rise);
}
bool Game::playBack(float dt) {
  if (over_) return false;
  for (dt *= pace(), owed_ += dt; owed_ >= World::kStep && !over_; owed_ -= World::kStep) {
    remember();
    if (!shown_->play(*offline_, played_) || (world_->phase() == Phase::RoundOver && world_->phaseTime() > kAfter)) { over_ = true; break; }
    show(offline_->events());
    follow();
  }
  update(dt, std::min(1.f, owed_ / World::kStep), {0, 0});
  return !over_;
}
float Game::slowed() const {
  const float t = float(played_ - decided_) * World::kStep;
  return t > -kSlowFrom && t < kSlowTo ? kSlow : 1.f;
}
}
