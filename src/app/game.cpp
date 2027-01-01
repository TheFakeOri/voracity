#include "game.h"
#include <cstdio>
#include <initializer_list>
#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>
#include "flat_view.h"
#include "front.h"
#include "hangar_view.h"
#include "court_view.h"
#include "input.h"
#include "look.h"
#include "mathx.h"
#include "maw_view.h"
#include "platform.h"
#include "shop.h"
#include "sounds.h"
namespace vor {
namespace {
constexpr float kMostTwist = 1.25f;       // radians between legs and upper body
constexpr float kLies = 2.4f;                    // seconds somebody who fell stays there, where they don't come back at once
constexpr float kDissolve = 0.65f, kAppear = 0.4f, kGhostLife = 0.26f;
constexpr size_t kMaxGhosts = 8;
constexpr float kSteers = .25f, kOrders = 14;         // with a controller: seconds a button is held until the stick moves its goal, and how far away an opponent may be for a piece to be sent there
constexpr float kSprung = 1.5f;           // metres up in the middle of a jump from a spring pad
const glm::vec3 kHexed(.34f, .16f, .72f);         // whoever can't use what moves them
constexpr float kRoarSkip = .25f, kEchoWait = .22f;   // the roar starts a little into its clip; how long before it runs a shadow can be seen
bool projected(const Camera& c, glm::vec3 world, glm::vec2 screen, glm::vec2& out) {        // pixels, top-left origin
  const glm::vec4 p = viewOf(c, screen.x / screen.y) * glm::vec4(world, 1);
  if (p.w <= .01f) return false;
  out = {(p.x / p.w * .5f + .5f) * screen.x, (.5f - p.y / p.w * .5f) * screen.y};
  return true;
}
constexpr int kEchoKey = 1000, kThingKey = 900;          // slashes of shadows and of things, apart from those of the fighters
constexpr int kFeintKey = 1 << 26;               // shots of copies, apart from the true ones
enum Pose { PoseIdle = 1, PoseRun, PoseDead, PoseLand, PoseReload, PoseRoar, PoseEnter, PoseShot, PoseHit = 1000, PoseCast = 100000 };
}

Game::Game(Content& content, const Roster& roster, bool versusBot, int level, uint32_t seed, bool log, Sounds* sounds) : content_(content), roster_(roster), sounds_(sounds), heard_(sounds), versusBot_(versusBot), log_(log), level_(level), seed_(seed) {
  opponent_ = content.playable(1) ? 1 : 0;
  newMatch();
}
glm::vec3 Game::teamColor(int team) const {
  const bool own = team == world_->fighters()[size_t(me_)].team;
  return team == kWild ? glm::vec3(.24f, .19f, .12f) : sides() ? lightOf(own ? tone::kOwn : tone::kFoe) : own ? glm::vec3(.13f, .30f, .48f) : glm::vec3(.48f, .11f, .065f);
}
int Game::foeOf(const Fighter& f) const {
  if (!crowd() || teamed() || f.team == world_->fighters()[size_t(side())].team || f.wild()) return -1;
  int n = 0;
  for (const Fighter& o : world_->fighters()) n += o.brain != Brain::Creature && !o.twin && o.team != world_->fighters()[size_t(side())].team && o.team < f.team;
  return n;
}
glm::vec3 Game::colorOf(const Fighter& f) const {
  const bool mine = f.id == side() || (f.brain == Brain::Creature && f.owner == side());
  if (const int n = foeOf(f); n > 0) return lightOf(foeTone(n));
  return !mine && f.team == world_->fighters()[size_t(side())].team ? sides() ? lightOf(tone::kMate) : glm::vec3(.09f, .37f, .29f) : teamColor(f.team);
}
glm::vec4 Game::toneOf(int id) const {
  const Fighter& f = world_->fighters()[size_t(id)];
  return id == side() || (f.brain == Brain::Creature && f.owner == side()) ? tone::kOwn : f.team == world_->fighters()[size_t(side())].team ? tone::kMate : f.wild() ? tone::kBrass : foeTone(std::max(0, foeOf(f)));
}
std::string Game::nameOf(int id) const {
  const Fighter& f = world_->fighters()[size_t(id)];
  return f.brain != Brain::Creature && size_t(id) < mode_.names.size() ? mode_.names[size_t(id)] : content_.defs[size_t(f.def)].name;
}
// The last blow has been shown again. Whoever won goes on at once, whoever lost can read why for a moment.
void Game::replayed() {
  seenAgain_ = true;
  if (!offline_ || match_ || world_->matchOver() || world_->phase() != Phase::RoundOver) return;
  offline_->rest(world_->phaseTime() + (stats_.recap().there && !crowd() ? 3.4f : .15f));
}
void Game::goOn() { if (seenAgain_ && offline_ && !match_ && !world_->matchOver() && world_->phase() == Phase::RoundOver) offline_->rest(world_->phaseTime() + .1f); }
int Game::nearestFoe(int fighter) const {
  const auto& all = world_->fighters();
  int best = -1;
  for (const Fighter& f : all)
    if (f.team != all[size_t(fighter)].team && f.brain != Brain::Creature && f.act != Act::Dead &&
        (best < 0 || glm::distance(f.pos, all[size_t(fighter)].pos) < glm::distance(all[size_t(best)].pos, all[size_t(fighter)].pos))) best = f.id;
  return best;
}
float Game::nearness(glm::vec2 pos) const { return crowd() ? saturate((24 - glm::distance(pos, world_->fighters()[size_t(eye_)].pos)) / 10) : 1; }

// Whoever has fallen watches a teammate, or else whoever did it.
void Game::watch(float dt) {
  const auto& all = world_->fighters();
  const auto stands = [&](int id) { return id >= 0 && all[size_t(id)].act != Act::Dead; };
  if (!crowd() || stands(me_) || opening()) { eye_ = me_, down_ = 0, killer_ = -1; return; }
  if (world_->phase() != Phase::Fighting) return;
  down_ += dt;
  if (down_ < 1.7f || (eye_ != me_ && stands(eye_))) return;
  int next = -1;
  for (const Fighter& f : all) if (f.brain != Brain::Creature && f.team == all[size_t(me_)].team && stands(f.id)) next = f.id;
  if (next < 0 && stands(killer_)) next = killer_;
  if (next < 0) next = nearestFoe(eye_);
  if (next >= 0) eye_ = next;
}
void Game::watchNext() {
  const auto& all = world_->fighters();
  for (int i = 1, n = int(all.size()); i <= n; ++i) {
    const Fighter& f = all[size_t((eye_ + i) % n)];
    if (f.brain == Brain::Creature || f.act == Act::Dead || f.id == me_) continue;
    eye_ = f.id;
    return;
  }
}

void Game::newMatch() {
  if (match_) return;
  std::vector<std::pair<int, int>> all{{character_, 0}};
  if (others_.empty()) all.push_back({opponent_, 1}); else all.insert(all.end(), others_.begin(), others_.end());
  for (const auto& [i, team] : all) if (std::string problem; !content_.prepare(i, problem)) logLine(problem);
  std::vector<std::pair<int, int>> kept;      // an item and the ability it is bound to: in training you keep your items when somebody else takes the field
  if (offline_ && training() && world_->market() == Market::Open) {
    const Fighter& f = world_->fighters()[size_t(me_)];
    for (int i = 0; i < kItems; ++i) if (f.items[i]) kept.push_back({f.items[i] - 1, f.self == character_ ? f.imbued[i] : 0});
  }
  offline_ = std::make_unique<World>(content_.arena, content_.defs, seed_ + uint32_t(matches_++), content_.shop);
  std::vector<int> teams;
  for (const auto& [who, team] : all) teams.push_back(team);
  const std::vector<glm::vec2> at = offline_->places(teams);
  for (size_t i = 0; i < all.size(); ++i) {
    offline_->addFighter(all[i].first, all[i].second, i == 0 ? (selfPlay_ ? Brain::Bot : Brain::Human) : versusBot_ ? Brain::Bot : Brain::Dummy, at[i]);
    if (i || selfPlay_) offline_->setLevel(int(i), BotLevel(level_));
  }
  offline_->camps(camps_ && rounds_ > 0), offline_->prizes(camps_ && rounds_ > 0), offline_->crates(camps_ && rounds_ > 0);
  offline_->seat();
  if (rounds_ > 0) offline_->playTo(rounds_, offline_->arena().limit);
  if (!content_.shop.items.empty()) offline_->market(rounds_ == 0 ? Market::Open : draftMode_ ? Market::Draft : Market::Rounds);
  if (stage_ > 0) {
    uint8_t items[kItems], imbued[kItems];
    std::copy(bag_.begin(), bag_.end(), items), std::copy(imbued_.begin(), imbued_.end(), imbued);
    offline_->resume(stage_ - 1, 0, items, imbued, quests_.data());
  }
  if (opens_) offline_->opening(World::kOpening);
  world_ = offline_.get();
  me_ = 0;
  mode_ = {versusBot_, false, {"You", versusBot_ ? std::string(kLevels[level_].name) + " bot" : "Dummy"}};
  mode_.stage = stage_;
  if (all.size() > 2) for (size_t i = 1; i < all.size(); ++i) {
    const auto same = [&](size_t end) { return std::count_if(all.begin() + 1, all.begin() + std::ptrdiff_t(end), [&](const auto& o) { return o.first == all[i].first; }); };
    mode_.names.resize(all.size());
    mode_.names[i] = content_.defs[size_t(all[i].first)].name + (same(i) > 0 ? " " + std::to_string(same(i) + 1) : "");
  }
  begin();
  lesson_.begin(lessons_ ? lessons_->of(character_) : nullptr);
  if (rounds_ == 0) for (size_t i = 0; i < kept.size(); ++i) {
    page_.ask(buying(kept[i].first));
    if (kept[i].second > 0) page_.ask(imbuing(int(i), kept[i].second));
  }
  if (log_) std::printf("%.2f match %s against %s (%s)\n", double(steps_) * World::kStep, content_.defs[size_t(character_)].name.c_str(),
                        content_.defs[size_t(opponent_)].name.c_str(), versusBot_ ? "bot" : "dummy");
}
void Game::start(const MatchPlan& plan, bool opening) {
  if (match_) return;
  nextCharacter_ = nextOpponent_ = -1;
  character_ = plan.me, opponent_ = plan.rival;
  others_.clear();
  if (plan.crowd()) for (int i = 1; i < plan.mode().fighters(); ++i) others_.push_back({plan.seat(i), plan.team(i)});
  content_.enter(plan.place());
  lessons_ = nullptr, worn_.clear();
  versusBot_ = !plan.training, level_ = std::clamp(plan.level, 0, 3);
  rounds_ = plan.training ? 0 : plan.rounds, draftMode_ = plan.draft, camps_ = plan.camps, stage_ = plan.run ? plan.stage : 0, bag_ = plan.items, imbued_ = plan.imbued, quests_ = plan.quests;
  opens_ = opening && !plan.training;
  newMatch();
  opens_ = false;
}
int Game::victor() const {
  if (replaying()) return -1;
  if (!world_->matchOver() || world_->phaseTime() < Hud::kEnding) return -1;
  int best = -1;
  for (const Fighter& f : world_->fighters())
    if (f.brain != Brain::Creature && f.act != Act::Dead && world_->score(f.team) >= world_->roundsToWin() && (best < 0 || f.id == me_)) best = f.id;
  return best;
}
float Game::pace() const {
  if (replaying()) return slowed();
  if (hurry_) return 4;
  if (match_ || !world_->matchOver()) return 1;
  return .24f + .76f * saturate((world_->phaseTime() - .28f) / .20f);
}
void Game::startOnline(net::Rollback& match, const std::vector<std::string>& names) {
  match_ = &match;
  lessons_ = nullptr, lesson_.begin(nullptr);
  world_ = &match.world();
  content_.enter(content_.placeOf(world_->arena()));
  me_ = match.me();
  nextCharacter_ = nextOpponent_ = -1;
  for (const Fighter& f : world_->fighters()) if (std::string problem; !content_.prepare(f.def, problem)) logLine(problem);
  character_ = world_->fighters()[size_t(me_)].def;
  mode_ = {true, true, names};
  if (std::count_if(world_->fighters().begin(), world_->fighters().end(), [](const Fighter& f) { return f.brain != Brain::Creature; }) > 2)      // there may be several bots
    for (const Fighter& f : world_->fighters()) if (f.brain == Brain::Bot && size_t(f.id) < mode_.names.size()) mode_.names[size_t(f.id)] = content_.defs[size_t(f.self)].name + " (bot)";
  begin();
  if (log_) {
    std::printf("%.2f online match, %d fighters:", double(steps_) * World::kStep, fighting_);
    for (int i = 0; i < fighting_; ++i) std::printf(" %s (%s, team %d)", content_.defs[size_t(world_->fighters()[size_t(i)].def)].name.c_str(), names[size_t(i)].c_str(), world_->fighters()[size_t(i)].team);
    std::printf("\n");
  }
}
void Game::endOnline() {
  lessons_ = nullptr;
  match_ = nullptr;
  rounds_ = 0, stage_ = 0, others_.clear();
  newMatch();
}
void Game::begin() {
  views_.assign(world_->fighters().size(), {});
  song_.reset(), choir_.reset();
  lag_ = {}, slow_ = 0;
  other_ = lent_ = {}, past_.reset(), tomorrow_.clear(), gates_.clear(), annals_.clear(), opened_ = pastness_ = 0;
  for (float& b : bubbled_) b = 0;
  fighting_ = int(std::count_if(world_->fighters().begin(), world_->fighters().end(), [](const Fighter& f) { return f.brain != Brain::Creature; }));
  eye_ = me_, killer_ = -1, down_ = 0;
  for (size_t i = 0; i < views_.size(); ++i) {
    const Fighter& f = world_->fighters()[i];
    FighterView& v = views_[i];
    v.before = v.pos = f.pos, v.bobBefore = f.bob;
    v.facingBefore = v.facing = f.facing;
    v.appear = 0;
    enter(i);
    if (const Kit* k = kit(i)) v.actor.begin(k->enter, v.facing);
  }
  out_ = 1;
  shotsBefore_.clear(); ghosts_.clear(); remains_.clear(); props_.clear(); midges_.reset(); life_.reset(content_, *world_);
  hearing_ = 0; echo_ = 1e3f; wheel_ = 0; turns_ = 0;
  watched_ = newest_ = 0; through_ = walked_ = fired_ = false; torn_ = 0; jolt_ = trance_ = surge_ = wrench_ = 0; insetAge_ = 1; dark_ = 0; hand_ = 1;
  effects_.reset(content_.arena, content_.art);
  wreckage_.reset(content_, *world_);
  camera_.setBounds(content_.arena.half);
  camera_.snap(views_[me_].pos);
  hud_.reset();
  stats_.begin(*world_, me_, mode_.names, mode_.online);
  entered_ = ended_ = posed_ = false;
  prize_ = 0, prizeSoon_ = prizeShown_ = prizeTaken_ = calling_ = 0, order_ = 0, pings_.clear();
  close_ = 0;
  camera_.setZoom(zoom_);
  if (sounds_ && !replaying()) sounds_->newMatch(*world_);
  if (!replaying()) tape_.clear();
  blow_ = -1, again_ = 0;
  hurt_ = 0;
  for (float& l : latched_) l = 0;
  for (float& u : used_) u = 0;
  page_.reset(), browsing_ = false;
  grow_ = draft_ = 0, ordering_ = -1;
  input_ = {};
  const int foe = nearestFoe(me_);
  input_.aim = aim_ = foe >= 0 ? world_->fighters()[size_t(foe)].pos : views_[size_t(me_)].pos + glm::vec2(0, 3);
  padAim_.reset(aim_ - world_->fighters()[size_t(me_)].pos);
  eyes_.reset(content_.hands[size_t(me().def)].get(), angleOf(safeDir(aim_ - me().pos, {0, 1})));
}
void Game::choose(int character, int opponent) {
  if (!content_.playable(character) || !content_.playable(opponent) || match_) return;
  if (!patient_ && !(content_.ready(character) && content_.ready(opponent))) {
    nextCharacter_ = character, nextOpponent_ = opponent;
    content_.begin(opponent, true), content_.begin(character, true);
    return;
  }
  nextCharacter_ = nextOpponent_ = -1;
  if (character != character_) {                 // everybody wears their own colour
    worn_.clear();
    if (progress_) { const Look look = progress_->look(character); worn_.push_back({progress_->mastery.color(look.dye), progress_->mastery.title(character, look.title)}); }
  }
  character_ = character, opponent_ = opponent;
  newMatch();
}
void Game::nextCharacter() {
  int next = nextCharacter_ >= 0 ? nextCharacter_ : character_;
  do next = (next + 1) % int(content_.defs.size()); while (!content_.playable(next));
  choose(next, nextOpponent_ >= 0 ? nextOpponent_ : opponent_);
}
void Game::nextOpponent() {
  int next = nextOpponent_ >= 0 ? nextOpponent_ : opponent_;
  do next = (next + 1) % int(content_.defs.size()); while (!content_.playable(next));
  choose(nextCharacter_ >= 0 ? nextCharacter_ : character_, next);
}
void Game::enter(size_t i) {
  FighterView& v = views_[i];
  const Fighter& f = world_->fighters()[i];
  v.def = f.def, v.held = weaponIn(f);
  v.actor.reset(kit(i), v.facing);
  v.manner.reset(&content_.looks[size_t(f.def)].rig, uint32_t(f.id) * 7 + uint32_t(f.def));
}
void Game::setVersusBot(bool on) { if (on != versusBot_) { versusBot_ = on; newMatch(); } }

// Whom the aim of a controller may go for: only those the player can see.
std::vector<PadAim::Foe> Game::padFoes() const {
  std::vector<PadAim::Foe> foes;
  if (blind()) return foes;
  const Fighter& me = world_->fighters()[size_t(me_)];
  for (size_t i = 0; i < views_.size(); ++i) {
    const Fighter& f = world_->fighters()[i];
    if (f.team != me.team && f.act != Act::Dead && !absent(f) && views_[i].seen > .5f) {
      foes.push_back({f.pos, world_->def(f.def).radius, {}, f.vel});
      if (i < feints_.size()) for (int n = 0; n < kFeints; ++n) if (feints_[i].there[n] > .5f) foes.push_back({feints_[i].walk[n].pos, world_->def(f.def).radius, {}, feints_[i].walk[n].vel});      // it knows no better than the player
    }
  }
  return foes;
}
// An ability whose button is held is aimed with its own reach, so that the whole way of the stick is of use.
glm::vec2 Game::stickPoint(const InputLayer& in, float dt) {
  const Fighter& me = world_->fighters()[size_t(me_)];
  PadAim::Want want{in.rightStick(), input_.move, 0, false, aimHelp_};
  std::vector<PadAim::Foe> foes = padFoes();
  crowned_ = in.padDown(Pad::Y) ? crowned_ + dt : 0;
  for (const int s : {int(Skill), int(Skill2), int(Skill3), int(Ult), int(Dash), int(Attack)}) {
    if (!input_.hold[s] && latched_[s] <= 0) continue;
    const AbilityDef& a = world_->ability(me, s);
    const Extent by = world_->extent(me, s);
    bool places = false, leaps = false, wall = false, hurts = false;
    for (const Effect& e : a.effects) {
      if (e.kind != EffectKind::Lob && e.kind != EffectKind::Place && e.kind != EffectKind::Summon && e.kind != EffectKind::AreaBurst && !e.toAim) continue;
      want.reach = std::max(want.reach, e.range * by.range);
      leaps |= e.toAim, places |= e.kind == EffectKind::Place;
      if (e.kind != EffectKind::Place || e.index < 0) continue;
      const ThingDef& k = world_->def(me.def).things[size_t(e.index)];
      wall |= !k.walls.empty();
      for (const Effect& does : k.effects) if (does.kind == EffectKind::Squares && does.lines == 4) for (PadAim::Foe& f : foes) f.off = besideSquare(me.pos, f.pos, scaled(does, by));
    }
    if (want.reach <= 0) continue;
    for (const Effect& e : a.effects) hurts |= e.damage > 0;
    want.id = s, want.held = a.onRelease, want.lands = !leaps || (hurts && s != Dash);
    want.exact = places && want.reach < PadAim::kFar;
    if (s != Attack) want.way = leaps ? PadAim::Way::Leap : wall ? PadAim::Way::Wall : PadAim::Way::Spot;
    // The thumb that holds this button can't push the stick next to it, so the other one does it, and the fighter stands still for so long.
    if (s == Ult && a.onRelease && crowned_ > kSteers && want.stick == glm::vec2(0)) want.stick = in.leftStick(), input_.move = {0, 0};
    break;
  }
  // An item that takes the fighter along goes all the way as well.
  for (int k = 0; k < kItemKeys && want.reach <= 0; ++k) {
    const int place = used_[k] > 0 ? world_->keyed(me, k) : -1;
    if (place < 0) continue;
    for (const Effect& e : world_->item(me, place)->power.effects) if (e.toAim) want.reach = e.range, want.way = PadAim::Way::Leap, want.lands = false, want.id = SlotCount + k;
  }
  return padAim_.update(me.pos, want, foes, dt);
}
// Only the diagonals around such a piece are dangerous. This is the square next to somebody, on the near side, that has them on one.
glm::vec2 Game::besideSquare(glm::vec2 from, glm::vec2 foe, const Effect& squares) const {
  const glm::vec2 way = safeDir(from - foe, {0, 1});
  return glm::vec2(way.x < 0 ? -1 : 1, way.y < 0 ? -1 : 1) * squares.size;
}
// An order of a controller: without a pointer the game proposes where the next piece goes, through the opponent who is meant or ahead of the
// fighter. A tap sends it there. While the button is held, a stick moves the goal.
glm::vec2 Game::proposal() const {
  const Fighter& me = world_->fighters()[size_t(me_)];
  const std::vector<PadAim::Foe> foes = padFoes();
  const PadAim::Foe* foe = aimHelp_ ? padAim_.meant(me.pos, foes, kOrders) : nullptr;
  glm::vec2 goal = me.pos + padAim_.dir() * 6.f, target = goal;
  const Thing* t = world_->piece(me, foe ? foe->pos : goal);
  if (!t) return goal;
  const ThingDef::Orders& o = world_->kind(*t).orders;
  if (foe) {
    target = foe->pos + foe->vel * std::min(.5f, glm::distance(t->pos, foe->pos) / o.speed);
    goal = o.leaps ? target : target + safeDir(target - t->pos, {0, 1}) * 1.3f;      // through, and out on the other side
  }
  if (o.leaps) return goal;
  // Nobody sees what stands in the way of a piece as well as the game does: past a statue or a corner it goes to the side that brings it closest.
  glm::vec2 best = goal;
  float least = 1e9f;
  for (const float turn : {0.f, .25f, -.25f, .5f, -.5f, .8f, -.8f, 1.1f, -1.1f}) {
    const glm::vec2 way = goal - t->pos, to = t->pos + dirOf(angleOf(way) + turn) * std::max(3.f, glm::length(way)), end = world_->bound(*t, turn == 0 ? goal : to), went = end - t->pos;
    const float along = glm::dot(went, went) > 0 ? saturate(glm::dot(target - t->pos, went) / glm::dot(went, went)) : 0;
    const float cost = glm::distance(t->pos + went * along, target) + .8f * std::abs(turn) + (glm::length(went) < 1 ? 6 : 0);
    if (cost < least - .01f) least = cost, best = turn == 0 ? goal : to;
  }
  return best;
}
glm::vec2 Game::padLook() const {
  if (ordering_ < kSteers) return padAim_.look();
  const glm::vec2 to = (orderAt_ - me().pos) / 9.f;
  return to / std::max(1.f, glm::length(to));
}
void Game::padOrder(const InputLayer& in, float dt) {
  const Fighter& me = world_->fighters()[size_t(me_)];
  const bool down = in.padDown(Pad::X);
  if (in.padPressed(Pad::X)) ordering_ = 0, orderAt_ = proposal();
  if (ordering_ < 0) { orderAt_ = proposal(); return; }
  const Thing* t = world_->piece(me, orderAt_);
  if (down) {
    ordering_ += dt;
    if (ordering_ < kSteers) { orderAt_ = proposal(); return; }
    const glm::vec2 stick = in.rightStick() != glm::vec2(0) ? in.rightStick() : in.leftStick();
    if (stick == in.leftStick()) input_.move = {0, 0};
    if (!t) return;
    bool slow = false;
    for (const PadAim::Foe& f : padFoes()) slow |= aimHelp_ && glm::distance(f.pos, orderAt_) < 1;
    orderAt_ = t->pos + PadAim::slide(orderAt_ - t->pos, stick, world_->kind(*t).orders.range * t->extent.range, slow, dt);
    return;
  }
  ordering_ = -1;
  if (t) grow_ = World::kStep, sent_ = true;
}
// The wheel makes the songs faster or slower. One key goes from the easy notes to the hard ones and back, and ends a song that is being played.
void Game::chooseSongs(const InputLayer& in, int by) {
  const Fighter& me = world_->fighters()[size_t(me_)];
  const int speeds = int(world_->def(me.def).music.speeds.size()), was = songs_ = std::min(songs_, world_->def(me.def).music.choices() - 1);
  int speed = std::clamp(songs_ / MusicDef::kHands + by + int(in.padPressed(Pad::Right)) - int(in.padPressed(Pad::Left)), 0, speeds - 1), hand = songs_ % MusicDef::kHands;
  if (in.keyPressed(GLFW_KEY_V)) speed = (speed + 1) % speeds;
  if (in.keyPressed(GLFW_KEY_G) || (in.padPressed(Pad::B) && !in.padDown(Pad::View))) {
    if (me.playing()) end_ = World::kStep; else hand = 1 - hand;
  }
  songs_ = speed * MusicDef::kHands + hand;
  if (songs_ != was && sounds_) sounds_->menu("move");
}
void Game::collectInput(const InputLayer& in, glm::vec2 pointerNdc, float dt) {
  glm::vec2 m(0);
  if (in.keyDown(GLFW_KEY_W) || in.keyDown(GLFW_KEY_UP)) m.y -= 1;
  if (in.keyDown(GLFW_KEY_S) || in.keyDown(GLFW_KEY_DOWN)) m.y += 1;
  if (in.keyDown(GLFW_KEY_A) || in.keyDown(GLFW_KEY_LEFT)) m.x -= 1;
  if (in.keyDown(GLFW_KEY_D) || in.keyDown(GLFW_KEY_RIGHT)) m.x += 1;
  input_.move = m == glm::vec2(0) ? m : glm::normalize(m);
  input_.sights = false, input_.rise = 0;
  // A button that was already down for something else does nothing here until it is let go: the one that closed the shop, or A and B while View makes them calls.
  // Only the trigger may stay down, so that the first shot can come with the start of a round.
  for (size_t p = 0; p < stale_.size(); ++p) stale_[p] = in.padDown(Pad(p)) && (stale_[p] || (shopped_ && Pad(p) != Pad::RT));
  shopped_ = false;
  if (in.padPressed(Pad::View)) asks_ = true;
  for (const Pad p : {Pad::A, Pad::B}) if (in.padDown(Pad::View) && in.padPressed(p)) call(p == Pad::B), stale_[size_t(p)] = true, asks_ = false;
  if (asks_ && !in.padDown(Pad::View)) toggleMoves(), asks_ = false;           // by itself it shows the abilities
  const auto down = [&](Pad p) { return in.padDown(p) && !stale_[size_t(p)]; };
  const auto pressed = [&](Pad p) { return in.padPressed(p) && !stale_[size_t(p)]; };
  if (in.keyPressed(GLFW_KEY_B)) call(false);
  if (in.keyPressed(GLFW_KEY_N)) call(true);
  if (eye_ != me_ && (in.buttonPressed(GLFW_MOUSE_BUTTON_LEFT) || in.padPressed(Pad::RT))) watchNext();
  padded_ = in.padded();
  if (padded_ && m == glm::vec2(0)) input_.move = in.leftStick();
  // A press between two steps reaches the next one. How long it waits for its turn is up to the simulation, which tells both players the same.
  const Fighter& me = world_->fighters()[size_t(me_)];
  auto slot = [&](int s, bool held, bool pressed) {
    const bool chooses = world_->ability(me, s).onRelease && world_->def(me.def).choices(s) > 1;      // the press only opens the list, and another one may be ready
    if (pressed) latched_[s] = World::kStep;
    if (chooses ? !held && !pressed && input_.hold[s] : pressed) refuse(s);
    input_.hold[s] = held;
  };
  auto keys = [&](int s, std::initializer_list<int> list, std::initializer_list<Pad> pads, int button = -1) {
    bool held = button >= 0 && in.buttonDown(button), hit = button >= 0 && in.buttonPressed(button);
    for (Pad p : pads) held |= down(p), hit |= pressed(p);
    for (int k : list) held |= in.keyDown(k), hit |= in.keyPressed(k);
    slot(s, held, hit);
  };
  // While a song is on, its three notes lie on the shoulder buttons from left to right, and for that two of them change places. Whoever holds one of them just then has to let it go first.
  const bool plays = me.playing();
  if (std::exchange(plays_, plays) != plays) for (const Pad p : {Pad::RB, Pad::LT}) stale_[size_t(p)] = in.padDown(p);
  keys(Attack, {}, {Pad::RT}, GLFW_MOUSE_BUTTON_LEFT);
  input_.refit = 0;
  if (me.bay == Bay::Choosing && !padded_) {                      // a card is taken by pressing on it, and only there
    const int at = hangar_view::cardAt(pointerNdc, aspect_, me);
    if (at > 0 && (glm::length(pointerNdc - pointed_) > .002f || input_.hold[Attack] || latched_[Attack] > 0)) input_.refit = uint8_t(at);
    if (at == 0) input_.hold[Attack] = false, latched_[Attack] = 0;
  }
  const int struck = me.scripting > 0 && !padded_ ? court_view::cardAt(pointerNdc, aspect_, *world_, me) : 0;      // a click on a page of the script forbids what is on it, and is no attack
  if (struck > 0) {
    if (in.buttonPressed(GLFW_MOUSE_BUTTON_LEFT)) wrote_ = struck;
    input_.hold[Attack] = false, latched_[Attack] = 0;
  }
  pointed_ = pointerNdc;
  const bool eyes = eyed();                                       // its numbers are weapons, and it looks down the sights with the right button. Also before and after it can look around, or the same key would be something else then
  if (eyes) {
    keys(Skill, {GLFW_KEY_Q}, {Pad::RB}), keys(Skill2, {GLFW_KEY_E}, {Pad::LB}), keys(Skill3, {GLFW_KEY_F}, {Pad::B}), keys(Ult, {GLFW_KEY_T}, {Pad::Y});
    input_.sights = in.buttonDown(GLFW_MOUSE_BUTTON_RIGHT) || down(Pad::LT);
  }
  const bool grows = eyes || world_->def(me.def).grow.exists() || world_->swarms(me) || world_->commands(me.def);      // then the right button belongs to that
  if (eyes) {}
  else if (grows) keys(Skill, {GLFW_KEY_1, GLFW_KEY_Q}, {Pad::RB});
  else if (world_->def(me.def).flat) keys(Skill, {GLFW_KEY_1, GLFW_KEY_Q}, {Pad::RB}, GLFW_MOUSE_BUTTON_RIGHT);
  else if (plays) keys(Skill, {GLFW_KEY_1, GLFW_KEY_Q}, {Pad::LT}, GLFW_MOUSE_BUTTON_RIGHT);
  else keys(Skill, {GLFW_KEY_1, GLFW_KEY_Q}, {Pad::RB}, GLFW_MOUSE_BUTTON_RIGHT);
  const bool orders = !eyes && !world_->def(me.def).grow.exists() && world_->commands(me.def);       // a controller has its own way for those
  // X on a controller loads the weapon, or does what only this fighter can. It is never a second button for an ability.
  const bool own = !orders && (grows || world_->loadsByHand(me)), mouse = grows && !eyes;
  input_.grow = (eyes && in.keyDown(GLFW_KEY_R)) || (mouse && in.buttonDown(GLFW_MOUSE_BUTTON_RIGHT)) || (own && down(Pad::X));
  if ((eyes && in.keyPressed(GLFW_KEY_R)) || (mouse && in.buttonPressed(GLFW_MOUSE_BUTTON_RIGHT)) || (own && pressed(Pad::X))) grow_ = World::kStep, sent_ = false;
  input_.draft = me.offered() && (in.keyDown(GLFW_KEY_G) || down(Pad::B));
  if (me.offered() && (in.keyPressed(GLFW_KEY_G) || pressed(Pad::B))) draft_ = World::kStep;
  if (!eyes) keys(Skill2, {GLFW_KEY_2, GLFW_KEY_E}, {Pad::LB}), keys(Skill3, {GLFW_KEY_3, GLFW_KEY_F}, {plays ? Pad::RB : Pad::LT}), keys(Ult, {GLFW_KEY_4, GLFW_KEY_R}, {Pad::Y});
  keys(Dash, {GLFW_KEY_SPACE, GLFW_KEY_LEFT_SHIFT, GLFW_KEY_RIGHT_SHIFT}, {Pad::A, Pad::LeftStick});
  if (const int s = std::exchange(wrote_, 0); s > 0) latched_[s] = World::kStep;
  constexpr int kItemKeyCodes[kItemKeys] = {GLFW_KEY_Z, GLFW_KEY_X, GLFW_KEY_C};
  constexpr Pad kItemPads[kItemKeys] = {Pad::Up, Pad::Down, Pad::RightStick};
  for (int k = 0; k < kItemKeys; ++k) {
    input_.use[k] = in.keyDown(kItemKeyCodes[k]) || down(kItemPads[k]);
    if (in.keyPressed(kItemKeyCodes[k]) || pressed(kItemPads[k])) used_[k] = .25f;
  }
  // The wheel and V go through the weapons, or through the choices of the ability whose key is held.
  wheel_ -= in.wheelSteps();
  const int steps = int(std::trunc(wheel_));
  wheel_ -= float(steps);
  turns_ = std::clamp(turns_ + steps + int(in.keyPressed(GLFW_KEY_V)) + int(in.padPressed(Pad::Right)) - int(in.padPressed(Pad::Left)), -4, 4);
  if (world_->def(me.def).flat) {
    turns_ = std::clamp(turns_ + int(in.padPressed(Pad::X)) - 2 * int(in.padPressed(Pad::Right)) + 2 * int(in.padPressed(Pad::Left)), -4, 4);       // to the right is clockwise
    if (docked(me)) turns_ = 0;
  }
  if (world_->def(me.def).music.exists()) chooseSongs(in, -steps), turns_ = 0;
  if (eyes) { if (inEyes()) lookAround(in, dt); return; }
  if (!cameras().empty()) {                      // the wheel goes through the cameras then
    if (const int by = turns_; by != 0) turnToCamera(by), turns_ = 0;
    if (in.keyPressed(GLFW_KEY_T) || in.buttonPressed(GLFW_MOUSE_BUTTON_MIDDLE) || (pressed(Pad::B) && !me.offered())) {
      lookThrough(!through_);
      walked_ = through_ && input_.move != glm::vec2(0);
    }
  }
  if (through_) {
    // Whoever looks through a camera stands still. Any key that does something brings back the usual view, only its light can be set off from here.
    if (input_.move == glm::vec2(0)) walked_ = false;
    bool leaves = input_.move != glm::vec2(0) && !walked_;
    for (const int s : {int(Attack), int(Skill), int(Skill2), int(Ult), int(Dash)}) leaves |= latched_[s] > 0;
    for (const float u : used_) leaves |= u > 0;
    if (leaves) lookThrough(false), fired_ = latched_[Attack] > 0;
    else { input_.move = {0, 0}; for (const int s : {int(Attack), int(Skill), int(Skill2), int(Ult), int(Dash)}) input_.hold[s] = false; return; }
  }
  if (fired_ && !input_.hold[Attack]) fired_ = false;        // the shot that ended it would have gone anywhere
  if (fired_) input_.hold[Attack] = false, latched_[Attack] = 0;
  if (padded_ && orders) padOrder(in, dt); else ordering_ = -1;
  aim_ = input_.aim = padded_ ? stickPoint(in, dt) : camera_.groundPoint(pointerNdc);      // last, as it depends on what is held
  // The view closes in during a glide. The place that was pointed at stays the goal until the pointer moves.
  const Fighter& f = world_->fighters()[size_t(me_)];
  steers_ = glm::length(input_.move) >= .1f;
  if (padded_ || !f.gliding() || f.castTime < .6f) goalAt_ = {9, 9};
  else if (glm::length(pointerNdc - goalAt_) > .004f) goalAt_ = pointerNdc, goal_ = aim_;
  else aim_ = input_.aim = goal_;
}

bool Game::inEyes() const {
  const Fighter& f = me();
  return world_->def(f.def).eyes.exists() && eye_ == me_ && f.act != Act::Dead && !opening() && victor() < 0;
}
bool Game::aside(glm::vec2 pos) const { glm::vec2 at; return !camera_.project(ground(pos, 1.2f), {1000, 1000}, at) || at.x < 0 || at.x > 1000; }

// Keys move it the way it looks, and the aim is a point far ahead. Only what is put down goes where the middle of the picture meets the ground.
void Game::lookAround(const InputLayer& in, float dt) {
  const Fighter& f = me();
  if (padded_) {
    bool near = false;                        // the stick is slower close to an opponent
    if (aimHelp_) for (size_t i = 0; i < views_.size(); ++i) {
      const Fighter& o = world_->fighters()[i];
      if (o.team == f.team || o.act == Act::Dead || absent(o) || views_[i].seen < .5f) continue;
      const glm::vec2 to = o.pos - f.pos;
      const float far = glm::dot(to, eyes_.forward());
      near |= far > 0 && glm::length(to - eyes_.forward() * far) < .75f + .02f * far;
    }
    eyes_.stick(in.rightStick(), look_ * (near ? .45f : 1.f), dt);
  } else eyes_.turn(in.travel(), look_);
  const glm::vec2 ahead = eyes_.forward(), m = input_.move;
  input_.move = eyes_.right() * m.x - ahead * m.y;
  input_.rise = eyes_.rise();

  // A number takes a weapon in hand, or chooses for the ability whose key is held.
  int slot = Attack;
  for (int s = Skill; s < kInputSlots; ++s) if (input_.hold[s] && s != Dash && world_->chosen(f.def, s) > 1) slot = s;
  const int n = world_->def(f.def).choices(slot);
  for (int i = 0; i < n && i < 9; ++i) if (in.keyPressed(GLFW_KEY_1 + i)) {
    const int to = ((i - f.pick[slot]) % n + n) % n;
    turns_ = to * 2 > n ? to - n : to;
  }

  bool places = false;
  for (int s = Skill; s < SlotCount; ++s) if (input_.hold[s] || latched_[s] > 0) for (const Effect& e : world_->ability(f, s).effects) places |= e.kind == EffectKind::Place;
  placing_ = places ? .2f : std::max(0.f, placing_ - dt);
  float far = 45;
  if (placing_ > 0) far = eyes_.rise() < -.05f ? std::min(14.f, world_->def(f.def).eyes.height / -eyes_.rise()) : 14.f;
  for (int i = 0; i < 2; ++i) if (std::abs(ahead[i]) > 1e-4f) far = std::min(far, ((ahead[i] > 0 ? 62.f : -62.f) - f.pos[i]) / ahead[i]);
  aim_ = input_.aim = f.pos + ahead * far;
}

std::vector<const Thing*> Game::cameras() const {
  std::vector<const Thing*> out;
  if (blind() || world_->fighters()[size_t(me_)].act == Act::Dead) return out;
  for (const Thing& t : world_->things()) if (t.owner == me_ && !t.gone && world_->kind(t).glare.exists() && t.age >= world_->kind(t).arm) out.push_back(&t);
  return out;
}
const Thing* Game::watched() const {
  const auto all = cameras();
  for (const Thing* t : all) if (t->id == watched_) return t;
  return all.empty() ? nullptr : all.back();
}
void Game::turnToCamera(int steps) {
  const auto all = cameras();
  const int n = int(all.size());
  if (n < 2) return;
  const Thing* now = watched();
  const int at = int(std::find(all.begin(), all.end(), now) - all.begin());
  watched_ = all[size_t(((at + steps) % n + n) % n)]->id;
  torn_ = 1, insetAge_ = 1;
  if (sounds_) sounds_->menu("move");
}
void Game::lookThrough(bool on) {
  if (through_ == on) return;
  through_ = on, torn_ = 1, insetAge_ = 1;
  if (sounds_) sounds_->menu(on ? "press" : "back");
}
// From the front of the housing, a little above the grass, over the ground ahead.
Camera Game::lensOf(const Thing& t) {
  const glm::vec2 dir = dirOf(t.angle);
  Camera c;
  c.eye = ground(t.pos + dir * .22f, .78f), c.target = ground(t.pos + dir * 5.f, .86f);
  c.fovY = .98f, c.nearZ = .1f, c.farZ = 90;
  return c;
}
bool Game::inset(FrameScene& scene) {
  constexpr float kEvery = 1.f / 16;             // a cheap camera, and a second picture costs time
  const Thing* t = watched();
  if (!t || through_ || opening() || victor() >= 0 || insetAge_ < kEvery) return false;
  insetAge_ = 0;
  scene = {};
  compose(scene, {1, 1}, false, t);
  return true;
}

// Says why nothing happens. A press that comes a little early is not refused, because it counts once the ability is ready.
void Game::refuse(int slot) {
  const Fighter& f = world_->fighters()[size_t(me_)];
  if (f.act == Act::Dead || world_->phase() != Phase::Fighting) return;
  const AbilityDef& a = world_->ability(f, slot);
  if ((f.split > 0 && slot == Skill) || (f.scripting > 0 && slot != Attack)) return;      // chooses
  if (slot == Ult && truth().window().open && truth().window().owner == me_) return;      // goes through the window
  if (slot != Dash && (f.playing() || (f.hush > 0 && slot != Ult))) return;      // the keys belong to the song
  if (slot == Attack && a.shells > 0 && f.shells <= 0 && f.reload > 0 && !f.swapped && sounds_) sounds_->refused("empty");
  if (slot == Attack && !f.seized && (f.swapped || world_->missed(f, slot, world_->choice(f, slot)) <= World::kBuffer)) return;      // its own rhythm is no reason to complain
  if (!a.exists() || (f.again[slot] > 0) || (slot == world_->def(f.def).swap.slot && f.swapped)) return;
  if (f.castSlot == Dash && slot == Dash && a.hop.window > 0) return;            // that one is about timing
  const float left = world_->wait(f, slot);
  const std::string near = !a.needed.empty() && a.needed.front() <= OfThing ? "No " + world_->def(f.def).things[size_t(OfThing - a.needed.front())].name + " near" : "";
  const char* why = !world_->owns(f, slot) ? (world_->def(f.def).deck.exists() ? "No card" : "None left") : a.needsRage && !f.enraged ? "Needs rage"
      : !world_->affords(f, slot, world_->choice(f, slot)) ? (!a.needed.empty() && a.needed.front() <= OfThing ? near.c_str() : std::any_of(a.effects.begin(), a.effects.end(), [](const Effect& e) { return e.kind == EffectKind::Detonate; }) ? "No rocket in the air" : world_->swarms(f) && slot == Skill3 ? "No other fly" : world_->swarms(f) && slot == Skill2 ? "Enough of them" : "Needs a sacrifice") : a.wields && world_->away(f) ? "Out of hand" : world_->barred(f, slot, world_->choice(f, slot)) ? "Hexed" : slot == Attack && f.seized ? "Overheated" : !world_->cues(f, slot, world_->choice(f, slot)) && left <= World::kBuffer ? "Nobody to write for" : !world_->timely(f, slot, world_->choice(f, slot)) ? (slot == Ult && !world_->other(f) && f.debt <= 0 && world_->untold(f) > 0 ? "The past is too short" : "Not at this time") : left > World::kBuffer && !world_->sooner(f, slot) ? "Not ready" : nullptr;
  if (!why) return;
  hud_.refuse(slot, why);
  if (sounds_) sounds_->refused();
}

void Game::idle() {
  input_.move = {0, 0};
  input_.grow = input_.draft = input_.sights = false, grow_ = draft_ = 0;
  turns_ = 0;
  for (int s = 0; s < SlotCount; ++s) latched_[s] = 0;
  for (bool& h : input_.hold) h = false;
  for (float& u : used_) u = 0;
  for (bool& u : input_.use) u = false;
}

void Game::shop(const InputLayer& in, glm::vec2 pointer, glm::vec2 screen, float dt) {
  shopped_ = true;
  page_.update(in, pointer, screen, *world_, me_, builds_, dt);
  if (sounds_) sounds_->menu(page_.sound());
  if (page_.left()) browsing_ = false, page_.reset();
}

void Game::remember() {
  for (size_t i = 0; i < views_.size(); ++i) {
    if (lag_.on() && int(i) != me_) continue;          // see behind()
    views_[i].before = world_->fighters()[i].pos;
    views_[i].facingBefore = world_->fighters()[i].facing;
    views_[i].highBefore = world_->fighters()[i].height;
    views_[i].bobBefore = world_->fighters()[i].bob;
  }
  if (lag_.on()) return;
  shotsBefore_.clear();
  for (const Projectile& p : world_->projectiles()) shotsBefore_.push_back({p.id, p.pos});
}
void Game::show(const std::vector<Event>& events) { graze(events); for (const Event& e : events) { if (log_) logEvent(e); stats_.event(*world_, e); lesson_.event(*world_, e, me_); if (progress_ && rounds_ > 0) progress_->event(*world_, e, me_); if (!swallowed(e)) handle(e); } told(); }

// What came out of an egg, all of it at once.
void Game::told() {
  const std::vector<Boon>& boons = world_->shop().boons;
  std::vector<std::string> lines;
  for (size_t b = 0; b < boons.size(); ++b) {
    if (!hatched_[b]) continue;
    Fighter one = world_->fighters()[size_t(me_)];
    std::fill(std::begin(one.items), std::end(one.items), uint8_t(0)), std::fill(std::begin(one.boons), std::end(one.boons), uint16_t(0));
    one.boons[b] = uint16_t(std::lround(float(hatched_[b]) * hatchedStrength_ * 4)), hatched_[b] = 0;
    for (std::string& line : statLines(boonsOf(*world_, one))) lines.push_back(std::move(line));
  }
  for (size_t i = 0; i < lines.size(); i += 3) {               // three to a line, there is only room for a few
    std::string text = lines[i];
    for (size_t k = i + 1; k < std::min(lines.size(), i + 3); ++k) text += ", " + lines[k];
    hud_.note(text, {.95f, .80f, .52f});
  }
}

// The opponent did something else than expected, so the world is another one now. The picture glides over to it instead of jumping.
void Game::catchUp() {
  if (!match_) return;
  const World* shown = world_;
  if (!past_) world_ = &truth();
  constexpr float kJump = 3;                  // metres: a leap or a new round is shown as it is
  std::vector<std::pair<glm::vec2, float>> was;
  for (const Fighter& f : world_->fighters()) was.push_back({f.pos, f.facing});
  std::vector<Event> late;
  if (match_->correct(late) && !(!lag_.on() && settle()))
    for (size_t i = 0; i < views_.size(); ++i) {
      if (lag_.on() && int(i) != me_) continue;
      const Fighter& f = world_->fighters()[i];
      FighterView& v = views_[i];
      const glm::vec2 moved = f.pos - was[i].first;
      const float turned = std::remainder(f.facing - was[i].second, 2 * kPi);
      v.before += moved, v.facingBefore += turned;
      v.off -= moved, v.offTurn -= turned;
      if (glm::length(v.off) > kJump) v.off = {0, 0}, v.offTurn = 0;
    }
  if (lag_.past.size() > 1) {                 // the picture isn't there yet
    std::vector<Event>& last = lag_.past.back().events;
    last.insert(last.end(), late.begin(), late.end());
    world_ = shown;
  } else tidings(late);
}

bool Game::step() {
  if (match_ && !match_->canStep()) return false;
  if (browsing_ && training() && page_.idle() && !lag_.on()) { remember(); return true; }      // the fight waits, only what is bought or sold happens
  if (lag_.on()) world_ = &truth();
  remember();
  if (past_) world_ = &truth();               // until arrive()
  Input in = input_;
  in.order = page_.order();
  if (order_ && !in.order) in.order = order_;
  order_ = 0;
  for (int k = 0; k < kItemKeys; ++k) in.use[k] = in.use[k] || used_[k] > 0, used_[k] = std::max(0.f, used_[k] - World::kStep);
  for (int s = 0; s < SlotCount; ++s) { in.hold[s] = in.hold[s] || latched_[s] > 0; latched_[s] = std::max(0.f, latched_[s] - World::kStep); }
  in.grow = in.grow || grow_ > 0, in.draft = in.draft || draft_ > 0;
  if (grow_ > 0 && sent_) in.aim = orderAt_;
  grow_ = std::max(0.f, grow_ - World::kStep), draft_ = std::max(0.f, draft_ - World::kStep);
  if (const Fighter& f = me(); world_->def(f.def).music.exists()) in.tune = end_ > 0 ? kEndSong : songs_ != f.speed * MusicDef::kHands + f.touch ? uint8_t(songs_ + 1) : uint8_t(0);
  end_ = std::max(0.f, end_ - World::kStep);
  in.turn = (turns_ > 0) - (turns_ < 0);
  turns_ -= in.turn;
  ++steps_;
  if (match_) {
    std::vector<Event> fresh;
    match_->step(net::pack(in), fresh);
    arrive(fresh);
  } else {
    if (rounds_ > 0) tape_.add(*offline_, {std::vector<Input>{in}, {}});
    if (lesson_.on()) offline_->hasten(me_);
    offline_->step(in);
    arrive(offline_->events());
  }
  if (match_) tape_.follow(*match_);
  lesson_.step(truth(), me_);
  if (lesson_.advanced() && sounds_) sounds_->menu(lesson_.done() ? "victory" : "lock");
  stats_.step(truth());
  if (offline_ && !match_) {                  // a moment longer for whoever wants to know what felled them
    const bool tells = stats_.recap().there && !crowd();
    if (truth().phase() != Phase::RoundOver) offline_->rest(World::kRoundOver);
    else if (!seenAgain_ && tells) offline_->rest(World::kRoundOver + 1.6f);
  }
  return true;
}

const Effect* Game::effectOf(const Event& e, int* from) const {
  if (e.fighter < 0 || e.fx.empty()) return nullptr;
  const Fighter& f = world_->fighters()[size_t(e.fighter)];
  const auto in = [&](const std::vector<Effect>& list) -> const Effect* { for (const Effect& x : list) if (x.fx == e.fx) return &x; return nullptr; };
  if (from) *from = f.def;
  if (e.item >= 0) {
    const PowerDef& p = world_->shop().items[size_t(e.item)].power;
    if (p.strikes && p.strike.fx == e.fx) return &p.strike;
    if (const Effect* x = in(p.effects)) return x;                 // if not, it repeats one of the fighter's own attacks
  }
  std::vector<int> all{e.def, f.def, f.self};  // it may have changed its form since then
  for (const Fighter& o : world_->fighters()) all.push_back(o.def), all.push_back(o.self);       // or sent back what somebody else threw
  for (int d : all) {
    if (d < 0) continue;
    if (from) *from = d;
    const CharacterDef& def = world_->def(d);
    for (int s = 0; s < SlotCount; ++s) for (int i = 0; i < def.choices(s); ++i) {
      const Effect* found = nullptr;
      AbilityDef::lists(def.ability(s, i), [&](const std::vector<Effect>& list) { if (!found) found = in(list); });
      if (found) return found;
    }
    for (const ThingDef& t : def.things) for (const auto* list : {&t.effects, &t.orders.pass, &t.roll}) if (const Effect* x = in(*list)) return x;
  }
  if (from) *from = f.def;
  for (const Fighter& o : world_->fighters()) for (int i = 0; i < kItems; ++i) if (const ItemDef* d = world_->item(o, i)) {       // a hit doesn't tell where it comes from
    if (d->power.strikes && d->power.strike.fx == e.fx) return &d->power.strike;
    if (const Effect* x = in(d->power.effects)) return x;
  }
  return nullptr;
}
FxStyle Game::eventStyle(const Event& e) const {
  if (e.fighter < 0) return {};
  int from = -1;
  const Effect* x = effectOf(e, &from);
  return styleFor(e.fx, x ? x->kind : EffectKind::MeleeCone, world_->def(x ? from : world_->fighters()[size_t(e.fighter)].def).color);
}

bool Game::blind() const { return fog_ >= .5f && world_->def(world_->fighters()[size_t(me_)].def).blind; }
bool Game::inView(glm::vec2 pos) const {      // a camera that lights up its surroundings shows them, too
  const Fighter& me = world_->fighters()[size_t(me_)];
  if (docked(me)) return false;
  return fog_ < .5f || (!blind() && ((world_->clearSight(me.pos, pos) && !world_->veiled(me.team, me.pos, pos)) || world_->litUp(me.team, pos) || (world_->swarms(me) && world_->swarmSees(me, pos))));
}
bool Game::audible(glm::vec2 pos) const {
  const Fighter& me = world_->fighters()[size_t(me_)];
  if (me.hearing > 0 || inView(pos)) return true;
  return blind() && std::any_of(world_->noises().begin(), world_->noises().end(), [&](const Noise& n) { return n.age < .5f && world_->hears(me, n) && glm::distance(n.pos, pos) < 2; });
}

// The body starts on the move that belongs to an ability.
void Game::begin(size_t index, int slot, int pick, float angle) {
  const Fighter& f = world_->fighters()[index];
  FighterView& v = views_[index];
  const CharacterDef& def = world_->def(f.def);
  const AbilityDef& a = def.ability(slot, pick);
  v.landed = v.roar = 0;
  if (slot != Dash) v.shot = -1;
  v.castSlot = slot; v.castShown = 0; v.fired = 0; ++v.castKey;
  const float quick = std::max(.05f, world_->pace(f, slot));       // items speed attacks up
  v.castFor = a.castTime + a.recover;
  for (const Effect& x : a.list(f.castRaged, f.castLast, f.charged >= 1, f.castBeat)) v.castFor = std::max(v.castFor, x.at + (x.kind == EffectKind::Dash ? x.duration : 0));
  v.jump.on = false;
  if (a.from == AbilityDef::From::ToCard || a.from == AbilityDef::From::OffCard) {      // up onto a card, or down from it
    const float length = std::max(.1f, a.effects.front().duration);
    v.jump = a.from == AbilityDef::From::ToCard ? FighterView::Jump{true, v.up, props_.height(f.castPoint), .75f, length} : FighterView::Jump{true, v.up, 0, .9f + .35f * v.up, length};
  }
  const Kit* k = kit(index);
  if (!k || v.def != f.def) return;
  v.castFor /= quick;
  const int gunAt = slot == Attack ? pick : slot == AltAttack ? def.choices(Attack) : -1;
  const Weapon* weapon = gunAt >= 0 && size_t(gunAt) < k->weapons.size() ? &k->weapons[size_t(gunAt)] : nullptr;
  if (slot == Attack || weapon) v.held = gunAt;
  if (const Move* m = weapon && f.castBeat == Sharp && k->sharp.length > 0 ? &k->sharp : weapon ? &weapon->fire : k->ability(a.id)) {
    const float at = a.effects.empty() ? 0 : a.effects[std::min(size_t(m->lands), a.effects.size() - 1)].at / quick;
    const float pace = m->fit ? m->length / std::max(.05f, v.castFor) : m->strike <= 0 ? quick : at < .02f ? 0.f : m->strike / at;
    const float late = f.castSlot == slot && f.castTime > 2.5f * World::kStep ? f.castTime : 0.f;           // online it may have begun a while ago
    v.actor.begin(*m, def.flat ? v.facing : angle, pace, weapon ? weapon->ownFire : ClipRef{}, true, late);
  }
}

void Game::handle(const Event& e) {
  const auto& fighters = world_->fighters();
  auto valid = [&](int id) { return id >= 0 && size_t(id) < fighters.size(); };
  const auto stagger = [&](int id) {
    FighterView& t = views_[size_t(id)];
    if (fighters[size_t(id)].castSlot >= 0) return;
    t.hitAnim = .28f; ++t.hitKey;
    if (const Kit* k = kit(size_t(id)); k && !t.actor.busy()) t.actor.begin(k->hit, t.actor.facing());
  };
  if (sounds_ && !(replaying() && e.kind == EventKind::RoundWon)) sounds_->event(*world_, e, me_, e.fighter == me_ || (e.other == me_ && e.kind != EventKind::Battered && e.kind != EventKind::Crumbled && e.kind != EventKind::Dented && e.kind != EventKind::Smashed) || audible(e.pos));   // what the fog hides is not heard either
  if (e.fighter == me_) song_.event(*world_, e);
  if (e.kind == EventKind::Noted || e.kind == EventKind::Missed || e.kind == EventKind::Sung) choir_.event(*world_, e, effects_);
  if (e.kind == EventKind::RoundWon) {
    if (!replaying()) hud_.roundWon(int(e.amount), fighters[me_].team, e.fighter);
    for (size_t i = 0; i < fighters.size(); ++i)
      if (fighters[i].act != Act::Dead && fighters[i].team == int(e.amount)) {
        if (const Kit* k = kit(i); k && !k->win.clips.empty()) views_[i].actor.begin(k->win, views_[i].actor.facing());
        else views_[i].manner.begin(Gesture::Cheer);
        if (int(i) == me_) eyes_.cheer();
      }
    return;
  }
  if (e.kind == EventKind::RoundStart) { hud_.roundStarted(), seenAgain_ = false; for (FighterView& v : views_) v.manner.land(.45f); return; }      // off they go
  if (middle(e)) return;
  if (e.kind == EventKind::Hunger) { camera_.shake(.4f); if (e.pick == 0) hud_.closes(); return; }
  if (e.kind == EventKind::Knell) { hud_.knell(); return; }
  if (e.kind == EventKind::ShopOpened || e.kind == EventKind::ShopClosed) { page_.finish(builds_), page_.reset(); idle(); return; }
  if (!valid(e.fighter)) return;
  FighterView& v = views_[size_t(e.fighter)];
  const Fighter& f = fighters[size_t(e.fighter)];
  const CharacterDef& def = world_->def(e.def >= 0 ? e.def : f.def);
  FxStyle style = eventStyle(e);
  const bool shown = e.fighter == me_ || inView(e.pos);   // what happens in the fog of war stays there
  props_.event(e, *world_);
  switch (e.kind) {
    case EventKind::Flown: case EventKind::Fallen: case EventKind::Emerged: case EventKind::Slipped: case EventKind::SlipOver: case EventKind::Posted: case EventKind::Unrolled: case EventKind::Recalled: case EventKind::Startled:
      swarm(e, styleFor("vesna", EffectKind::AreaBurst, def.color), shown);
      break;
    case EventKind::Skipped: case EventKind::Rejoined: case EventKind::Opened: case EventKind::Shut: case EventKind::Crossed: case EventKind::Rewritten: case EventKind::Parted: case EventKind::Chosen: case EventKind::Lent:
    case EventKind::Left: case EventKind::Retracing: case EventKind::Lapsed: case EventKind::Repaid: case EventKind::Rehearsing: case EventKind::Enacted: case EventKind::Stilled: case EventKind::Stirred: case EventKind::Caught:
      clockwork(e, shown);
      break;
    case EventKind::Clanged: case EventKind::Moored: case EventKind::Launched: case EventKind::Tolled: case EventKind::TollOver:
      bell(e, shown);
      break;
    case EventKind::Maddened: case EventKind::Entranced: case EventKind::Woken: case EventKind::Scripting: case EventKind::Shelved: case EventKind::Scripted: case EventKind::OffScript: case EventKind::Beheld:
      playhouse(e, shown);
      break;
    case EventKind::CastStart: {
      const AbilityDef& a = def.ability(e.slot, e.pick);
      if (e.fighter == me_) latched_[e.slot < kInputSlots ? e.slot : int(Attack)] = 0;
      if (e.fighter == me_ && !a.effects.empty() && a.effects.front().kind == EffectKind::Reap &&
          std::none_of(fighters.begin(), fighters.end(), [&](const Fighter& t) { return std::any_of(t.lasting.begin(), t.lasting.end(), [&](const Status& s) { return s.by == f.id && s.kind == a.effects.front().index; }); }))
        hud_.word(ground(e.pos, content_.looks[size_t(f.def)].height + 1.1f), "No open cuts");
      begin(size_t(e.fighter), e.slot, e.pick, angleOf(e.dir));
      if (!kit(size_t(e.fighter)) || v.def != f.def) break;
      const float quick = std::max(.05f, world_->pace(f, e.slot));
      if (const Content::Hands* own = e.fighter == me_ ? content_.hands[size_t(f.def)].get() : nullptr) {       // the same for the hands the player sees
        const bool gun = e.slot == Attack && size_t(e.pick) < own->kit.weapons.size();
        const Move* m = gun ? &own->kit.weapons[size_t(e.pick)].fire : own->kit.ability(a.id);
        const float at = m && !a.effects.empty() ? a.effects[std::min(size_t(m->lands), a.effects.size() - 1)].at / quick : 0.f;
        if (m) eyes_.hands().begin(*m, 0, m->fit ? m->length / std::max(.05f, v.castFor) : m->strike <= 0 ? quick : at < .02f ? 0.f : m->strike / at, {}, true);
      }
      break;
    }
    case EventKind::EffectFired: {
      // Which effect of the ability this is: the next one in order that carries the same fx id.
      const std::vector<Effect>& list = def.ability(std::max(0, e.slot), e.pick).list(f.castRaged, f.castLast, f.charged >= 1, f.castBeat);
      const Effect* effect = e.item >= 0 ? effectOf(e) : nullptr;
      const bool aside = e.item < 0 && e.slot == AltAttack && f.castSlot == Dash && def.abilities[AltAttack].inLeap;      // from the middle of a leap, which goes on
      if (aside) { v.shot = 0, v.fired = 0; if (e.fighter == me_) latched_[Attack] = 0; }
      if (e.item < 0) for (size_t i = size_t(v.fired); i < list.size() && !effect; ++i)
        if (list[i].kind != EffectKind::Dash && list[i].fx == e.fx) { effect = &list[i]; v.fired = int(i) + 1; }
      if (!effect && e.item < 0) effect = effectOf(e);      // a note
      if (effect && effect->spends) v.bursts = true;
      if (!effect || !shown) break;
      if (effect->kind == EffectKind::MeleeCone && e.fx == "vesna_sting") effects_.prick(e.pos, e.dir, e.amount, .92f, style);
      else if (effect->kind == EffectKind::MeleeCone) {
        effects_.slash(e.fighter, e.pos, e.dir, e.amount, e.item >= 0 ? effect->halfAngle : scaled(*effect, world_->extent(f, e.slot)).halfAngle, style, v.actor.ready() ? v.actor.sweep() : -1.f), v.sway += e.dir * 1.7f;
        if (effect->guard > 0 && e.fighter == me_) camera_.shake(effect->damage > 30 ? .22f : .07f);
      } else if (effect->kind == EffectKind::Beam) effects_.ignition(tipOf(size_t(e.fighter)), e.dir, style), camera_.shake(.45f * nearness(e.pos));
      else if (effect->kind == EffectKind::Projectile) {
        if (effect->wielded) { effects_.slash(e.fighter, e.pos - e.dir * .6f, e.dir, 1.7f, 1.2f, style); camera_.shake(.10f * nearness(e.pos)); break; }
        if (e.fx == "thimble_shell") { effects_.cannon(ground(e.pos + e.dir * .5f, 1.2f), e.dir, style); camera_.shake(.36f * nearness(e.pos)); break; }
        if (glm::vec3 at; e.fighter == me_ && inEyes() && style.gun) {
          eyes_.shot(e.pick);
          if (eyes_.muzzle(*content_.renderer, at)) effects_.near(eyes_.zoom() > 2 ? .16f : .34f), effects_.muzzle({at.x, at.z}, e.dir, {.03f, at.y}, style), effects_.near(1);
          break;
        }
        if (style.stuff == FxStyle::Tone) {
          effects_.blast(ground(f.pos + e.dir * .55f, 1.75f), e.dir, style), v.sway -= e.dir * (.7f * style.weight);
          if (style.weight > 1) camera_.shake((e.fx.ends_with("finale") ? .30f : .09f) * nearness(e.pos));
          break;
        }
        if (style.gun) v.sway -= e.dir * (style.gun == 2 ? 3.4f : style.gun == 3 ? .5f : .55f);        // every pellet pushes
        if (style.gun) v.manner.recoil(e.dir, style.gun == 2 ? 1.6f : style.gun == 3 ? .22f : .40f);
        if (shown && style.gun) life_.startle(e.pos, 9);
        effects_.muzzle(style.gun ? f.pos : e.pos, e.dir, muzzleOf(e.fighter), style);   // a gun is measured from the body
        if (style.gun && e.fighter == me_) camera_.shake(style.gun == 2 ? .28f : style.gun == 3 ? .16f : .05f);
        if (effect->splash > 0) camera_.shake(.12f * nearness(e.pos));
      } else if (effect->kind == EffectKind::Feed) { if (world_->coils(me())) effects_.windfall(e.pos); }
      else if (effect->kind == EffectKind::Hood) effects_.shut(ground(e.pos, .7f), v.coils.head, true), camera_.shake(.08f * nearness(e.pos));
      else if (effect->kind == EffectKind::Storm) camera_.shake(.6f * nearness(e.pos));
      else if (effect->kind == EffectKind::Place && e.fx == "organ_rises") effects_.pipes(e.pos, 2.2f, style), camera_.shake(.5f * nearness(e.pos));
      else if (e.fx.starts_with("water_")) {
        effects_.tide(e.pos, e.amount, style, e.fx == "water_finale" ? 1.f : e.fx == "water_ring" ? .45f : 0.f);
        if (e.fx == "water_finale") camera_.shake(.28f * nearness(e.pos));
      } else if (e.fx == "great_finale") effects_.chord(e.pos, e.amount, style), camera_.shake(1.f * nearness(e.pos));
      else if (effect->kind == EffectKind::AreaBurst) {
        if (style.stuff == FxStyle::Tone) { effects_.toll(e.pos, e.amount, style); camera_.shake(.08f * nearness(e.pos)); break; }
        if (e.fx == "vesna_burst") { effects_.putrid(e.pos, e.amount, style); midges_.scatter(ground(e.pos, 1), e.amount * 1.6f, 15); camera_.shake(.5f * nearness(e.pos)); break; }
        effects_.burst(e.pos, e.amount, style);
        camera_.shake(.22f * style.weight * nearness(e.pos));
      }
      break;
    }
    case EventKind::Broken:
      if (v.actor.ready() && f.stunned <= 0) v.actor.cancel();
      if (e.fighter == me_) eyes_.hands().cancel();
      if (e.fighter == me_) hud_.broken(e.slot), hud_.word(ground(e.pos, content_.looks[size_t(f.def)].height + 1.1f), "Interrupted");
      break;
    case EventKind::Hit: {
      if (!valid(e.other)) break;
      FighterView& t = views_[size_t(e.other)];
      const float heavy = saturate(e.amount / 24.f);
      if (shown) effects_.hit(e.pos, e.dir, style, heavy);
      if (shown && e.fx == "scale_scrape") effects_.scrape(e.pos, e.dir, heavy);
      if (shown && e.fx == "dry_river") effects_.grind(e.pos, e.dir);
      if (inEyes()) {
        const Fighter& victim = fighters[size_t(e.other)];
        if (e.other == me_ && valid(e.fighter) && e.fighter != me_) eyes_.hurt(safeDir(fighters[size_t(e.fighter)].pos - victim.pos, -e.dir), heavy);
        else if (e.fighter == me_ && e.other != me_) { eyes_.struck(e.pick == 1, victim.act == Act::Dead || victim.health <= 0); if (sounds_) sounds_->struck(e.pick == 1); }
      }
      const bool light = e.amount < 5;       // bullets and burning come many times a second and must not freeze the pose
      const bool bleeding = style.stuff == FxStyle::Blood, many = bleeds(fighters[size_t(e.other)]);      // many: nothing but this may happen to it that would not happen to a copy
      if (many) hud_.hurt(e.other, 0, e.amount / std::max(1.f, world_->most(fighters[size_t(e.other)])));
      t.flash = std::max(t.flash, bleeding ? .3f : light ? .55f : 1.f); t.health.hold = .45f;
      if (!bleeding) t.jolt = e.dir * (light ? .04f : .1f + .16f * heavy);
      if (!bleeding) t.sway += e.dir * (light ? .7f : (2.4f + 4.6f * heavy) * (fighters[size_t(e.other)].castSlot >= 0 ? 1.f : .3f));      // whoever is free reels in a clip of its own, which leans far enough
      if (style.gun == 3) {                  // one pellet is nothing, a chest full of them is
        const float before = t.pelted;
        t.pelted += e.amount;
        if (before < 8 && t.pelted >= 8) {
          if (!many) t.stop = .05f;
          t.jolt = e.dir * .18f;
          stagger(e.other);
          if (e.fighter == me_ || e.other == me_) camera_.shake(.2f);
        }
      }
      if (!bleeding && !many) t.manner.blow(e.dir, style.gun == 3 ? .06f : light ? .10f : .25f + .75f * heavy);
      if (!light) {
        if (!many) t.stop = .045f + .05f * heavy;
        if (!style.gun && e.slot != Skill3) v.stop = .03f + .04f * heavy;
        stagger(e.other);
      }
      if (shown || e.other == me_) hud_.damage(ground(e.pos, content_.looks[size_t(fighters[size_t(e.other)].def)].height + .6f), e.amount, e.type, e.other == me_,
                  fighters[size_t(e.other)].pos.x < fighters[size_t(e.fighter)].pos.x ? -1.f : 1.f);   // on the side away from the attacker
      if (const Effect* x = effectOf(e); x && x->brittle) crumble(e, x->index);
      if (e.other == me_ && valid(e.fighter) && e.fighter != me_ && !bleeding && e.amount >= .5f) {
        const Fighter& by = fighters[size_t(e.fighter)];       // whoever can't be seen isn't given away: only the way the blow came from is
        hud_.struck(views_[size_t(e.fighter)].seen > .5f && by.act != Act::Dead ? safeDir(by.pos - fighters[size_t(me_)].pos, -e.dir) : safeDir(-e.dir, {0, 1}), heavy);
      }
      if (e.amount >= 13) camera_.shake((.22f + .4f * heavy) * nearness(e.pos));
      if (e.other == me_) { lookThrough(false); hurt_ = std::min(1.f, hurt_ + (light ? .12f : .35f) + .5f * heavy); if (!bleeding) camera_.shake(light ? .05f : .18f); }
      break;
    }
    case EventKind::WallHit:
      if (const Effect* x = effectOf(e); x && x->brittle) crumble(e, x->index);
      else if (inView(e.pos)) effects_.wallHit(e.pos, e.dir, style, e.amount);
      break;
    case EventKind::Answered:
      if (!shown) break;
      effects_.sendBack(e.pos - e.dir * .55f, -e.dir, styleFor("steel", EffectKind::MeleeCone, {1, 1, 1}));
      hud_.word(ground(e.pos, content_.looks[size_t(f.def)].height + 1.1f), "Answered");
      v.stop = std::max(v.stop, .05f);
      if (valid(e.other)) views_[size_t(e.other)].stop = .08f;
      camera_.shake(e.fighter == me_ || e.other == me_ ? .3f : .1f);
      break;
    case EventKind::Reaped:
      if (!valid(e.other) || !(inView(e.pos) || e.other == me_)) break;
      effects_.cuts(e.pos, int(e.amount), style);
      views_[size_t(e.other)].stop = .05f + .012f * e.amount;
      camera_.shake((.08f + .05f * e.amount) * nearness(e.pos));
      break;
    case EventKind::Rolled:
      if (inView(e.pos)) effects_.thud(e.pos, .8f), effects_.wallHit(e.pos - e.dir * .6f, e.dir, styleFor("dust", EffectKind::Projectile, {1, 1, 1}));
      camera_.shake(.16f * nearness(e.pos));
      v.stop = std::max(v.stop, .035f);
      break;
    case EventKind::Slammed:
      if (!inView(e.pos) && e.fighter != me_) break;
      effects_.burst(e.pos + e.dir * .4f, 1.5f, styleFor("dust", EffectKind::AreaBurst, def.color));
      effects_.wallHit(e.pos + e.dir * .5f, e.dir, styleFor("dust", EffectKind::Projectile, {1, 1, 1}));
      camera_.shake(.7f * nearness(e.pos));
      break;
    case EventKind::DashStart:
      if (def.abilities[Dash].hop.window > 0) style.stuff = FxStyle::Light;
      v.dashDir = e.dir; v.dashStyle = style; v.streak = 0;
      if (const Kit* k = kit(size_t(e.fighter)); k && f.castSlot < 0) v.actor.begin(k->jump, angleOf(e.dir));    // a spring pad threw it
      if (!shown) break;
      if (def.summon.hover > 0) { if (const Effect* x = effectOf(e)) effects_.dart(e.pos, e.dir, x->range, style); break; }
      if (def.abilities[Dash].hop.window > 0) effects_.leap(e.pos, e.dir, int(e.amount));
      else effects_.dashStart(e.pos, e.dir, style);
      if (const Effect* x = effectOf(e); style.stuff == FxStyle::Steel && x && x->hitOnPass)
        effects_.slash(e.fighter, e.pos, e.dir, x->radius + .75f, 1.9f, style);     // the blade goes round while he runs
      break;
    case EventKind::EchoStart:
      if (shown) for (const Echo& x : world_->echoes()) if (x.owner == e.fighter && x.from == e.pos) effects_.slash(kEchoKey + x.id, e.pos, e.dir, x.radius + .75f, 1.9f, style);
      break;
    case EventKind::RageFull:
      v.roar = content_.looks[size_t(f.def)].clips.roar.duration - kRoarSkip;
      if (shown) { effects_.roar(e.pos); camera_.shake(e.fighter == me_ ? .3f : .12f); }
      break;
    case EventKind::RageOver: if (shown) effects_.calm(e.pos); break;
    case EventKind::Reload: {
      const Kit* k = kit(size_t(e.fighter));
      if (k && size_t(e.pick) < k->weapons.size() && v.def == f.def) {
        const Weapon& w = k->weapons[size_t(e.pick)];
        v.actor.begin(w.reload, v.actor.facing(), w.reload.length / std::max(.1f, e.amount), w.ownReload);
      }
      if (const Content::Hands* own = e.fighter == me_ ? content_.hands[size_t(f.def)].get() : nullptr; own && size_t(e.pick) < own->kit.weapons.size())
        if (const Weapon& w = own->kit.weapons[size_t(e.pick)]; !w.reload.clips.empty()) eyes_.hands().begin(w.reload, 0, w.reload.length / std::max(.1f, e.amount), w.ownReload);
      if (shown && def.ability(Attack, e.pick).shells <= 8) effects_.shells(e.pos, e.dir, muzzleOf(e.fighter).y, std::min(3, world_->ammo(f, e.pick) - f.shells));
      break;
    }
    case EventKind::Executed:
      if (!valid(e.other)) break;
      hud_.word(ground(e.pos, content_.looks[size_t(fighters[size_t(e.other)].def)].height + 1.7f), "Executed");
      camera_.shake(.5f * nearness(e.pos));
      break;
    case EventKind::DashEnd:
      if (def.abilities[Dash].hop.window > 0) v.landed = .25f;
      v.manner.land(def.abilities[Dash].hop.window > 0 ? .8f : .35f);
      if (shown && def.summon.hover <= 0) effects_.dashEnd(e.pos, e.dir);
      break;
    case EventKind::Moved: {
      const bool door = std::any_of(def.things.begin(), def.things.end(), [&](const ThingDef& d) { return d.portal && d.id == e.fx; }) || e.fx == "portal";
      const glm::vec2 way = f.pos - e.pos;
      v.before = v.pos = f.pos, v.bobBefore = f.bob, v.off = {}, v.jump.on = false;
      effects_.parted(-(e.fighter + 1));
      if (e.fighter == me_ && door && !posing()) camera_.carry(way, f.pos);
      if (!shown && !inView(f.pos)) break;
      if (door) { for (const glm::vec2 at : {e.pos, f.pos}) if (e.fighter == me_ || inView(at)) effects_.ripple(at, 1.05f, style, .8f); }
      else if (def.bell.exists() && e.other == e.fighter) {       // nothing but weight: both ends of a chain are jerked through the dust
        for (const glm::vec2 at : {e.pos, f.pos}) effects_.burst(at, .9f, style), effects_.skid(at, way * (at == e.pos ? 1.6f : .8f));
        v.pendulum = {};
      } else effects_.jump(e.pos, f.pos, style);
      if (e.fighter == me_) camera_.shake(door ? .06f : .24f);
      break;
    }
    case EventKind::Refitting:
      if (!shown) break;
      effects_.thud(e.pos, .8f);
      break;
    case EventKind::Fitted:
      if (e.fighter == me_ && size_t(e.pick) < def.hangar.refits.size()) hud_.note(def.hangar.refits[size_t(e.pick)].name + (e.amount > 1 ? " x" + std::to_string(int(e.amount)) : ""), {.98f, .80f, .50f});
      break;
    case EventKind::Inbound:
      v.before = v.pos = f.pos, v.bobBefore = f.bob, v.off = {}, v.jump.on = false;
      effects_.parted(-(e.fighter + 1));
      if (e.fighter == me_) camera_.snap(f.pos);
      break;
    case EventKind::Arrived:
      if (e.fighter == me_ || f.team == fighters[size_t(me_)].team || world_->canSee(fighters[size_t(me_)], f)) v.seen = 1;      // it was there all the way down
      if (!shown && !inView(f.pos)) break;
      effects_.thud(f.pos, 1.1f);
      if (e.fighter == me_) camera_.shake(.22f);
      break;
    case EventKind::Passed: {
      const int id = int(e.amount);
      std::erase_if(shotsBefore_, [&](const ShotBefore& s) { return s.id == id; });
      if (e.fx == "critical_mass") wild_ |= uint64_t(1) << unsigned(e.fighter);
      effects_.parted(id);
      const Thing *in = nullptr, *out = nullptr;
      for (const Thing& t : world_->things()) if (t.id == e.other) in = &t;
      if (in) out = world_->mate(*in);
      const bool big = e.fx == "critical_mass";
      if (inView(e.pos)) effects_.ripple(e.pos, 1.15f, styleFor("portal", EffectKind::Projectile, def.color), big ? 1.5f : .6f);
      if (out && inView(out->pos)) effects_.ripple(e.pos + out->pos - in->pos, 1.15f, styleFor("portal", EffectKind::Projectile, def.color), big ? 1.7f : .6f);
      if (big) camera_.shake(.22f * nearness(e.pos));
      break;
    }
    case EventKind::Gathered:
      if (!inView(e.pos) && e.fighter != me_) break;
      effects_.gathered(e.pos, e.amount, style);
      camera_.shake(.4f * nearness(e.pos));
      break;
    case EventKind::Detonated: {
      const bool wild = e.fx == "critical_mass" && (wild_ >> unsigned(e.fighter) & 1);
      if (e.fx == "critical_mass") wild_ &= ~(uint64_t(1) << unsigned(e.fighter));
      if (!inView(e.pos) && e.fighter != me_) break;
      if (e.fx == "critical_mass") {
        effects_.meltdown(e.pos, e.amount, style, styleFor("portal", EffectKind::AreaBurst, def.color).color, wild ? 1.f : 0.f);
        camera_.shake((wild ? 1.f : .7f) * std::max(0.f, 1 - glm::distance(e.pos, fighters[size_t(eye_)].pos) / 13));
        break;
      }
      const Effect* x = effectOf(e);
      const float near = std::max(0.f, 1 - glm::distance(e.pos, fighters[size_t(eye_)].pos) / 12);
      if (!x) break;
      if (e.fx.starts_with("pawn") || e.fx.starts_with("regnant")) {      // wood and stone that break open over a light
        const bool queen = e.fx.starts_with("regnant");
        effects_.burst(e.pos, e.amount, style);
        effects_.burst(e.pos, e.amount * .8f, styleFor("dust", EffectKind::AreaBurst, def.color));
        if (queen) effects_.thud(e.pos, e.amount * 1.3f);
        camera_.shake((queen ? .8f : e.fx == "pawn" ? .06f : .26f) * near);
        break;
      }
      if (e.fx.starts_with("bone_")) { effects_.clatter(e.pos, e.amount, style); camera_.shake((e.fx == "bone_finale" ? .5f : .06f) * near); break; }
      if (style.stuff == FxStyle::Tone) { effects_.toll(e.pos, e.amount, style); camera_.shake(.16f * near); break; }
      if (e.fx.starts_with("hole_close")) { effects_.implode(e.pos, e.amount, style); camera_.shake(.75f * near); break; }
      if (e.fx == "thimble_shell") { effects_.shellBurst(e.pos, e.amount, style); camera_.shake(.85f * near); break; }
      if (e.fx == "snag_burst") { effects_.snare(e.pos, e.amount, styleFor("", EffectKind::MeleeCone, def.color)); camera_.shake(.4f * near); break; }
      if (x->blind > 0) { effects_.flash(e.pos); camera_.shake(.2f * near); }
      else if (x->burn > 0) { effects_.ignite(e.pos, e.amount); camera_.shake(.15f * near); }
      else if (x->light > 0) effects_.snapshot(e.pos, e.amount);
      else if (x->kind == EffectKind::AreaBurst && style.stuff != FxStyle::Light) {       // iron teeth, blades: a trap
        effects_.burst(e.pos, e.amount, styleFor("dust", EffectKind::AreaBurst, def.color));
        effects_.slash(kThingKey, e.pos, e.dir, e.amount * .9f, kPi, style);
        camera_.shake(.3f * near);
      }
      else if (x->damage > 0) { effects_.explosion(e.pos, e.amount), life_.startle(e.pos, 14); camera_.shake((x->kind == EffectKind::AreaBurst ? .45f : .75f) * near); }
      else effects_.thud(e.pos, .4f);
      break;
    }
    case EventKind::Placed: {
      if (relicEvent(e, shown)) break;
      const ThingDef* t = nullptr;
      for (const ThingDef& d : def.things) if (d.id == e.fx) t = &d;
      if (e.fighter == me_ && t && !t->loot.empty() && e.slot == Ult) hud_.note(t->name + " is on the map", rarityColor(Mythic));
      if (t && t->robes) break;                      // or it would be plain what they are
      if (!t || !shown || t->pickup || t->smoke > 0 || !t->loot.empty()) break;      // a chest makes its own dust when it lands
      if (t->portal) break;
      if (t->id == "cloud") { effects_.leak(e.pos, t->area * .8f, styleFor("cloud", EffectKind::AreaBurst, def.color)); break; }
      effects_.thud(e.pos, t->walls.empty() ? std::max(t->half.x, .3f) : 1.3f);
      if (t->grid > 0 && e.fighter == me_) camera_.shake(.06f);
      break;
    }
    case EventKind::Sprung: relicEvent(e, shown); break;
    case EventKind::Ordered:
      if (const Kit* k = kit(size_t(e.fighter)); k && v.def == f.def && !v.actor.busy() && f.castSlot < 0 && f.stunned <= 0) v.actor.begin(k->order, angleOf(e.dir));
      break;
    case EventKind::Squares: if (shown || inView(e.pos)) effects_.spread(e.pos, e.amount, style); break;
    case EventKind::Stepped: if (inView(e.pos)) effects_.shatter(e.pos, style); break;
    case EventKind::Bounced:
      if (e.fx == "blade_throw") { if (inView(e.pos) || e.fighter == me_) effects_.ricochet(e.pos, e.dir, style), camera_.shake(.06f * nearness(e.pos)); break; }
      if (inView(e.pos)) effects_.wallHit(e.pos, -e.dir, styleFor("dust", EffectKind::Projectile, {1, 1, 1})), effects_.thud(e.pos, .5f), camera_.shake(.05f); break;
    case EventKind::Ate: {
      if (v.coils.exists() && (e.amount > 3 || v.coils.gulps.size() < 6)) v.coils.gulps.push_back({0, std::min(.55f, .12f + .055f * e.amount)});
      if (shown && (e.fighter == me_ || v.seen > .5f)) effects_.swallow(ground(world_->skull(f).front, .62f), world_->coils(me()) ? orbColor(int(e.amount)) : def.color * .6f, e.amount);
      if (e.fighter == me_ && e.amount > 3) camera_.shake(.12f);
      break;
    }
    case EventKind::Turned: if (inView(e.pos)) effects_.deflect(e.pos, e.dir, style.color); break;
    case EventKind::Sprinted: case EventKind::Dragged: break;                 // seen for as long as they last
    case EventKind::Struck: if (inView(e.pos)) effects_.wallHit(e.pos, e.dir, styleFor("bullet", EffectKind::Projectile, {1, 1, 1})); break;
    case EventKind::Reflected:
      if (!inView(e.pos) && e.fighter != me_) break;
      if (e.other < 0) {                           // off the blade
        effects_.sendBack(e.pos, e.dir, styleFor("", EffectKind::MeleeCone, def.color));
        v.stop = std::max(v.stop, .08f);                  // it takes good timing, so it may be felt
        camera_.shake(e.fighter == me_ ? .34f : .12f);
      } else effects_.wallHit(e.pos, -e.dir, styleFor("steel", EffectKind::MeleeCone, {1, 1, 1})); break;
    case EventKind::Charged:
      if (shown && e.amount >= 1) effects_.ready(ground(v.pos + dirOf(v.facing) * .5f, 1.25f), styleFor("", EffectKind::MeleeCone, def.color)), camera_.shake(e.fighter == me_ ? .10f : 0.f);
      break;
    case EventKind::Rays:
      if (!inView(e.pos) && !shown) break;
      effects_.starRay(ground(e.pos, 1.15f), ground(e.pos + e.dir * e.amount, .8f), style), camera_.shake(.07f * nearness(e.pos));
      if (flared_ != std::pair(e.other, steps_)) effects_.starFlare(ground(e.pos, 1.25f), style), flared_ = {e.other, steps_};      // once for all that leave together
      break;
    case EventKind::Returned:
      if (shown && def.bell.exists()) { effects_.skid(f.pos, f.bobVel * .2f), v.manner.recoil(safeDir(f.bobVel, {0, 1}), .5f); break; }
      if (shown) effects_.ready(ground(v.pos + dirOf(v.facing) * .4f, 1.2f), styleFor("", EffectKind::MeleeCone, def.color));
      break;
    case EventKind::Swallowed: if (inView(e.pos) || e.fighter == me_) effects_.shatter(e.pos, styleFor("", EffectKind::AreaBurst, def.color)); break;
    case EventKind::Dented: case EventKind::Smashed: {
      wreckage_.blow(e);
      if (!inView(e.pos) || Force(e.pick) == Force::Fire) break;
      Wall spot;
      const bool gone = e.kind == EventKind::Smashed;
      spot.center = e.pos, spot.half = glm::vec2(gone ? Crate::kRadius : .25f), spot.circle = true, spot.height = Crate::kHeight;
      effects_.crumble(spot, Stuff::Wood, gone ? e.dir : -e.dir, gone ? .45f : .2f, gone ? .8f : .35f);
      if (gone) camera_.shake(.04f * nearness(e.pos));
      break;
    }
    case EventKind::Battered: case EventKind::Crumbled: {
      wreckage_.blow(e);
      if (!inView(e.pos)) break;
      const Piece& p = world_->pieces()[size_t(e.other)];
      const Force how = Force(e.pick);
      const float power = how == Force::Blast ? 1.f : how == Force::Blunt ? .6f : .3f;
      if (e.kind == EventKind::Crumbled) {
        effects_.crumble(p.shape, p.shape.stuff, e.dir, power, 1);
        camera_.shake((p.wall >= 0 && p.shape.tall() ? .22f : .06f) * nearness(e.pos));
      } else if (how != Force::Fire) {
        Wall spot = p.shape;
        spot.center = e.pos, spot.half = glm::min(spot.half, glm::vec2(.35f));
        effects_.crumble(spot, p.shape.stuff, -e.dir, power * .6f, std::min(1.f, .3f + e.amount));
      }
      break;
    }
    case EventKind::Gone: {
      if (relicEvent(e, shown)) break;
      for (const ThingDef& t : world_->def(f.self).things) if (t.robes && t.id == e.fx && inView(e.pos)) { effects_.sinks(e.pos, glm::vec3(.62f, .48f, .16f)); return; }      // nobody has been in there
      if (e.amount != 2) break;
      for (const CharacterDef* d : {&def, &world_->def(f.self)}) for (const ThingDef& t : d->things)
        if (t.id == e.fx) {
          if (inView(e.pos)) effects_.rubble(e.pos, glm::vec2(e.dir.y, -e.dir.x), t.walls.empty() ? t.radius : t.roll.empty() ? 1.5f : t.radius, !t.roll.empty() ? glm::vec3(.40f, .36f, .31f) : e.fx.starts_with("steel") ? glm::vec3(.42f, .44f, .47f) : e.fx.starts_with("stone") ? glm::vec3(.46f, .43f, .39f) : glm::vec3(.44f, .32f, .20f));
          return;
        }
      break;
    }
    case EventKind::Aided:
      if (e.fx == "found") {
        const AbilityDef& a = world_->def(e.def).ability(e.slot, e.pick);
        const int rarity = e.slot == Attack ? int(e.amount) : 0;
        if (e.fighter == me_) hud_.note(rarity > 0 ? std::string(rarityName(rarity)) + " " + a.name : a.name + " x" + std::to_string(int(e.amount)), rarityColor(rarity));
        if (shown) effects_.aura(e.pos, rarityColor(rarity) * .8f);
        break;
      }
      if (e.fx == "supply" && e.fighter == me_) hud_.note(std::string(f.material == 2 ? "Steel" : "Stone") + " for " + std::to_string(int(e.amount)) + " buildings", rarityColor(0));
      if (!shown) break;
      if (e.fx == "heal") effects_.aura(e.pos, {.55f, 1.f, .55f}), hud_.gain(ground(e.pos, content_.looks[size_t(f.def)].height + .6f), e.amount, false);
      else if (e.fx == "shield") effects_.shell(e.pos, false, e.dir), effects_.aura(e.pos, {.55f, .78f, 1.f}), hud_.gain(ground(e.pos, content_.looks[size_t(f.def)].height + .6f), e.amount, true);
      else if (e.fx == "boost") effects_.aura(e.pos, {1.f, .75f, .45f});
      else if (e.fx == "marshal_guard") effects_.aura(e.pos, style.color), hud_.gain(ground(e.pos, content_.looks[size_t(f.def)].height + .6f), e.amount, true);
      if (e.fx == "hear" && e.fighter == me_) echo_ = 0;
      break;
    case EventKind::ShieldBroke: v.manner.blow(e.dir, .3f); if (shown) effects_.shell(f.pos, true, e.dir), effects_.wallHit(e.pos, -e.dir, styleFor("steel", EffectKind::MeleeCone, {1, 1, 1})); break;
    case EventKind::Became:
      if (shown) effects_.burst(e.pos, 1.3f, styleFor("dust", EffectKind::AreaBurst, def.color));
      if (e.fighter == me_) turns_ = 0;
      break;
    case EventKind::Tribute: leave(e, int(e.amount), true); if (shown) effects_.aura(e.pos, {1.f, .72f, .38f}); break;
    case EventKind::Drew: if (const Kit* k = kit(size_t(e.fighter)); k && v.def == f.def && !v.actor.busy() && f.castSlot < 0 && f.stunned <= 0) v.actor.begin(k->draw, v.actor.facing()); break;
    case EventKind::Drafted:
      if (const Kit* k = kit(size_t(e.fighter)); k && v.def == f.def && !v.actor.busy() && f.castSlot < 0 && f.stunned <= 0) v.actor.begin(k->draft, v.actor.facing());
      if (e.fighter == me_) hud_.note(def.ability(e.slot, e.pick).name + " goes into your deck", {.95f, .80f, .52f});
      break;
    case EventKind::ItemUsed: case EventKind::ItemSprung: itemEvent(e, shown); break;
    case EventKind::Rifted:
      if (e.amount > 0) { v.before = v.pos = f.pos, v.highBefore = f.height, v.bobBefore = f.bob; break; }
      if (shown) effects_.burst(e.pos, 1.2f, styleFor("rift", EffectKind::Rift, def.color)), camera_.shake(.14f * nearness(e.pos));
      break;
    case EventKind::Alighted: v.manner.land(1); if (inView(e.pos) || shown) effects_.thud(e.pos, .8f), camera_.shake(e.fighter == me_ ? .10f : 0.f); break;
    case EventKind::Earned:
      if (shown && e.amount > 0) effects_.coins(e.pos, int(std::sqrt(e.amount)));
      if (e.fighter == me_ && e.amount > 0) hud_.earned(ground(e.pos, 1.2f), int(e.amount));
      break;
    case EventKind::Quested: if (e.fighter == me_) hud_.note(world_->shop().items[size_t(e.item)].name + " can be fused in the shop", glm::vec4{.55f, .85f, .5f, 1}); break;
    case EventKind::Hatched:
      if (shown) effects_.aura(e.pos, {1.f, .78f, .3f});
      if (e.fighter == me_) ++hatched_[size_t(e.pick)], hatchedStrength_ = e.amount;
      break;
    case EventKind::Perched: v.manner.land(.7f); if (shown) camera_.shake(e.fighter == me_ ? .08f : 0.f); break;
    case EventKind::Expired: if (!v.bursts) leave(e, int(e.amount), false); break;
    case EventKind::Summoned: {
      const int hitKey = v.hitKey, castKey = v.castKey;
      v = {};
      v.hitKey = hitKey, v.castKey = castKey;
      v.before = v.pos = e.pos;
      v.facingBefore = v.facing = angleOf(e.dir);
      v.seen = shown;
      v.appear = content_.looks[size_t(f.def)].clips.enter.clip >= 0 ? 1.f : 0.f;
      enter(size_t(e.fighter));
      if (f.fly) v.up = props_.rise(e.pos), v.appear = f.entering > 0 ? 0.f : 1.f;
      if (!shown) break;
      if (f.fly) { if (f.entering > 0) effects_.hatch(e.pos, styleFor("vesna", EffectKind::AreaBurst, def.color)); break; }
      if (def.summon.hover > 0) { effects_.unwind(e.pos, styleFor("", EffectKind::Dash, def.color), true); break; }
      effects_.thud(e.pos, world_->def(f.def).radius + .4f);
      if (world_->def(f.def).summon.boss) camera_.shake(.4f);
      break;
    }
    case EventKind::Death:
      if (f.brain == Brain::Creature) { leave(e, v.def, false); break; }
      if (def.swarm.exists()) midges_.scatter(ground(e.pos, 1), 3, 6);
      v.dead = std::max(v.dead, 0.f); v.castSlot = -1; v.hitAnim = 0;     // online the body may have fallen already
      effects_.death(e.pos, styleFor("", EffectKind::AreaBurst, def.color));
      camera_.shake(.6f * nearness(e.pos));
      v.stop = std::max(v.stop, .11f);                 // the last blow is held a little longer than any other
      if (valid(e.other) && e.other != e.fighter) views_[size_t(e.other)].stop = std::max(views_[size_t(e.other)].stop, .09f);
      blow_ = valid(e.other) && e.other != e.fighter ? e.other : -1;
      if (blow_ >= 0 && crowd()) views_[size_t(blow_)].manner.begin((uint64_t(blow_) + steps_) % 2 == 0 ? Gesture::Cheer : Gesture::Nod);
      if (int by = e.other; crowd()) {
        if (valid(by) && fighters[size_t(by)].brain == Brain::Creature) by = fighters[size_t(by)].owner;
        const bool wild = valid(e.other) && fighters[size_t(e.other)].wild();
        if (!valid(by) || by == e.fighter) by = -1;
        if (e.fighter == me_) killer_ = by;
        const auto who = [&](int id) { return id == me_ ? std::string("You") : nameOf(id); };
        hud_.fell(wild ? world_->def(fighters[size_t(e.other)].def).name : by < 0 ? "" : who(by), wild ? tone::kBrass : by < 0 ? tone::kDim : toneOf(by), who(e.fighter), toneOf(e.fighter));
      }
      break;
    case EventKind::Noted: case EventKind::Sung: {
      const Kit* k = kit(size_t(e.fighter));
      if (!k || v.def != f.def || f.act == Act::Dead || f.stunned > 0 || f.dashing || (e.kind == EventKind::Noted && e.def < 0)) break;
      const Move& m = e.kind == EventKind::Sung ? k->finish : int(e.amount) < Near ? k->falter : k->keys[std::clamp(e.pick, 0, 2)];
      if (e.kind == EventKind::Sung && e.amount <= 0) break;                 // it was cut short
      v.actor.begin(m, v.actor.facing(), 0);
      break;
    }
    case EventKind::Respawn: {
      HealthView fresh;
      int castKey = v.castKey, hitKey = v.hitKey;
      v = {};
      v.castKey = castKey; v.hitKey = hitKey; v.health = fresh; v.appear = 0;
      v.seen = shown;
      v.before = v.pos = e.pos;
      v.facingBefore = v.facing = f.facing;
      enter(size_t(e.fighter));
      if (absent(f)) break;
      if (e.fighter == me_) { out_ = 1; const int foe = nearestFoe(me_); eyes_.reset(content_.hands[size_t(f.def)].get(), foe >= 0 ? angleOf(safeDir(fighters[size_t(foe)].pos - f.pos, dirOf(f.facing))) : f.facing); }
      if (const Kit* k = kit(size_t(e.fighter))) v.actor.begin(k->enter, v.facing);
      if (shown) effects_.respawn(e.pos, styleFor("", EffectKind::AreaBurst, teamColor(f.team)));
      break;
    }
    default: break;
  }
}

bool Game::showsMusic(const Fighter& f) const { return world_->def(f.def).music.exists() && f.act != Act::Dead && world_->phase() == Phase::Fighting; }
float Game::ahead() const { return alpha_ - 1 + float(beat_) * .001f / World::kStep + (match_ ? float(net::Rollback::kDelay) : 0.f); }
// A blow that lands holds the pose for a moment. What that costs is caught up with right after, so the next blow still lands on time.
float Game::passes(FighterView& v, float dt) {
  constexpr float kHold = .05f, kHurry = .6f;
  v.stop = std::max(0.f, v.stop - dt);
  if (v.stop > 0) { v.owed += dt * (1 - kHold); return dt * kHold; }
  const float extra = std::min(v.owed, dt * kHurry);
  v.owed -= extra;
  return dt + extra;
}

void Game::animate(size_t index, float dt) {
  const Fighter& f = world_->fighters()[index];
  const CharacterLook& look = content_.looks[size_t(f.def)];
  const ClipSet& clips = clipsOf(f);
  const AbilityDef& dash = world_->def(f.def).abilities[Dash];
  const bool leaping = f.castSlot == Dash && dash.hop.window > 0;
  FighterView& v = views_[index];
  auto duration = [&](int clip) { return clip >= 0 && size_t(clip) < look.info.size() ? look.info[size_t(clip)].duration : 0.f; };
  // Hit-stop holds the pose; the cast clock then catches up with the simulation, which never waits.
  const float adt = passes(v, dt);
  v.hitAnim = std::max(0.f, v.hitAnim - dt);
  v.landed = std::max(0.f, v.landed - dt);
  // The legs run where the fighter goes while the body looks where it aims; past a quarter turn they run backwards.
  const float speed = glm::length(f.vel), cycle = duration(clips.run);
  if (v.cycle > 0 && cycle > 0) v.stride *= cycle / v.cycle;    // another run clip goes on with the same foot
  v.cycle = cycle;
  const bool moving = speed > .4f && f.act != Act::Dead && !f.dashing;
  float wanted = 0;
  if (moving) {
    const float away = std::remainder(angleOf(f.vel) - v.facing, 2 * kPi), edge = kPi / 2 + (v.backwards ? -.2f : .2f);
    v.backwards = std::abs(away) > edge;
    wanted = std::clamp(v.backwards ? std::remainder(away + kPi, 2 * kPi) : away, -kMostTwist, kMostTwist);
    if (cycle > 0) v.stride += (v.backwards ? -1.f : 1.f) * adt * std::clamp(speed * cycle / clips.runStride, .5f, 2.2f);
    if (cycle > 0) v.stride -= cycle * std::floor(v.stride / cycle);
    v.step += speed * dt;
    if (v.step > clips.runStride * .5f) {
      v.step = 0;
      const bool flies = world_->def(f.def).summon.flies;
      if (v.seen > .5f && !flies) step(index, f.vel, false);
      if (v.seen > .5f && world_->def(f.def).summon.boss && !flies) camera_.shake(.07f);
      if (sounds_) sounds_->step(*world_, f.id, v.pos, v.seen > .5f || audible(v.pos));
    }
  }
  v.legs += (wanted - v.legs) * damp(16, dt);
  // A shot in the middle of a leap: the upper body goes through the shot and works the bolt, the legs go on leaping or running.
  const ClipSet::Action& aimed = clips.ability[AltAttack];
  if (v.shot >= 0) v.shot += adt;
  if (!f.swapped || f.act == Act::Dead || f.stunned > 0 || (f.castSlot >= 0 && !leaping) || aimed.clip < 0 || aimed.strike + v.shot >= aimed.duration) v.shot = -1;
  const bool shooting = v.shot >= 0;
  v.legsClip = -1;
  float rate = 1;
  constexpr float kStrikeFade = .06f, kSettle = .17f;      // a move starts at once and dies away softly
  const float settle = v.anim.key() >= PoseHit ? kSettle : Animator::kFade;
  if (f.act == Act::Dead) {
    v.anim.play(clips.death >= 0 ? clips.death : clips.idle, PoseDead, duration(clips.death), clips.death < 0);
    v.dead = std::max(0.f, v.dead) + dt;
  } else if (f.entering > 0 && clips.enter.clip >= 0) {
    v.anim.play(clips.enter.clip, PoseEnter, clips.enter.duration, false);
    v.anim.setTime(saturate(1 - f.entering / std::max(.01f, world_->def(f.def).summon.enter)) * clips.enter.duration);
    rate = 0;
  } else if (shooting) {
    if (leaping && f.dashing) {
      const ClipSet::Action& leap = f.hops > 0 ? clips.chain : clips.ability[Dash];
      v.castShown = std::max(0.f, f.castTime - (1 - alpha_) * World::kStep);
      v.legsClip = leap.clip, v.legsTime = std::min(.999f, v.castShown / std::max(.05f, world_->castEffects(f).front().duration)) * leap.duration;
    } else if (v.landed > 0 && clips.land.clip >= 0 && (leaping || speed < .4f)) {
      v.legsClip = clips.land.clip, v.legsTime = std::min(.25f - v.landed, clips.land.duration * .999f);
    }
    v.anim.play(aimed.clip, PoseShot, aimed.duration, false, aimed.strike, kStrikeFade);
    v.anim.setTime(aimed.strike + v.shot);
    rate = 0;
  } else if (v.landed > 0 && clips.land.clip >= 0 && (leaping ? !f.dashing : f.castSlot < 0 && glm::length(f.vel) < .4f)) {
    v.anim.play(clips.land.clip, PoseLand, clips.land.duration, false);
  } else if (f.castSlot >= 0 && clips.ability[f.castSlot].clip >= 0) {
    const ClipSet::Action& action = leaping && f.hops > 0 ? clips.chain : clips.ability[f.castSlot];
    const std::vector<Effect>& list = world_->castEffects(f);
    const float target = std::max(0.f, f.castTime - (1 - alpha_) * World::kStep);
    if (v.stop <= 0) v.castShown = target - v.castShown < 2 * World::kStep ? target : std::min(target, v.castShown + dt * 3);
    v.anim.play(action.clip, PoseCast + v.castKey, action.duration, false, 0, kStrikeFade);
    if (leaping) v.anim.setTime(std::min(.999f, v.castShown / std::max(.05f, list.front().duration)) * action.duration);
    else v.anim.setTime(strikeWarp(v.castShown, list.empty() ? 0 : list.front().at, v.castFor, action.strike, action.duration));
    rate = 0;
  } else if (f.stunned > 0 || v.hitAnim > 0) {
    v.anim.play(clips.hit, PoseHit + v.hitKey, duration(clips.hit), false, 0, kStrikeFade);
    rate = 1.4f;
    if (f.stunned > .15f && v.anim.time() > duration(clips.hit) * .5f) rate = .05f;   // hang in the reeling pose until it wears off
  } else if (v.roar > 0 && clips.roar.clip >= 0) {
    v.anim.play(clips.roar.clip, PoseRoar, clips.roar.duration, false, kRoarSkip);
    v.roar -= adt;
  } else if (f.reload > 0 && clips.reload.clip >= 0) {
    v.anim.play(clips.reload.clip, PoseReload, clips.reload.duration, false);
    v.anim.setTime((1 - saturate((f.reload + (1 - alpha_) * World::kStep) / std::max(.05f, f.reloadFor))) * clips.reload.duration);
    rate = 0;
  } else if (moving) {
    v.anim.play(clips.run, PoseRun, cycle, true, 0, settle);
    v.anim.setTime(v.stride);
    rate = 0;
  } else {
    v.anim.play(clips.idle, PoseIdle, duration(clips.idle), true, 0, settle);
  }
  v.anim.advance(adt, rate);
  v.running += ((moving ? saturate(speed / 2.5f) : 0.f) - v.running) * damp(18, dt);
}

// The same for characters with a kit, whose body the actor moves.
void Game::animateActor(size_t index, float dt) {
  const Fighter& f = world_->fighters()[index];
  const Kit& k = *kit(index);
  FighterView& v = views_[index];
  const float adt = passes(v, dt);
  if (v.castSlot >= 0) {
    v.castShown += dt;
    // A cast that ended before anything came of it was broken off, or online it never happened.
    if (f.castSlot < 0) { if (v.fired == 0 && v.castShown < v.castFor * .6f && f.act != Act::Dead && !f.dashing) v.actor.cancel(); v.castSlot = -1; }
  }
  if (f.act == Act::Dead) { v.actor.hold(k.death, false); v.dead = std::max(0.f, v.dead) + dt; }
  else if (f.stunned > 0) v.actor.hold(k.stunned.length > 0 ? k.stunned : k.hit, true);
  else if (v.actor.doing(k.stunned) || v.actor.doing(k.death)) v.actor.cancel();
  if (const Move* swung = world_->heaves(f) ? k.ability("swung") : nullptr) {
    if (f.clapper == Clapper::Moored && f.act != Act::Dead) v.actor.hold(*swung, true);
    else if (v.actor.doing(*swung)) v.actor.cancel();
  }
  if (f.gliding() && f.act != Act::Dead) v.actor.hold(k.glide, true);
  else if (v.actor.doing(k.glide)) v.actor.begin(k.land, v.facing);
  if (f.charging > 0 && f.act != Act::Dead && f.stunned <= 0) v.actor.hold(k.charge, true);
  else if (v.actor.doing(k.charge)) v.actor.cancel();
  if (const int want = world_->away(f) || world_->def(f.def).sheath.exists() ? world_->choice(f, Attack) : weaponIn(f); v.held != want && size_t(want) < k.weapons.size() && f.act != Act::Dead) {
    if (k.swap.clips.empty() || k.weapons.size() > size_t(world_->def(f.def).choices(Attack))) v.held = want;       // the ability that swaps has a move of its own
    else if (!(v.actor.busy() && v.actor.nextWeapon() == want) && f.castSlot < 0) v.actor.swapTo(want);
  }
  // A move may have got in the way of reloading. The hands go back to it where they left off.
  if (f.reload > 0 && f.castSlot < 0 && f.stunned <= 0 && f.act != Act::Dead && !v.actor.busy() && size_t(f.pick[Attack]) < k.weapons.size() && v.held == f.pick[Attack])
    if (const Weapon& w = k.weapons[size_t(v.held)]; !w.reload.clips.empty())
      v.actor.begin(w.reload, v.actor.facing(), w.reload.length / std::max(.1f, f.reloadFor), w.ownReload, false, f.reloadFor - f.reload);
  const float speed = glm::length(f.vel), stride = k.stances.front().stride[0];
  if (speed > .4f && f.act != Act::Dead && !f.dashing && !f.aloft() && !world_->def(f.def).flat && !world_->def(f.def).wings) {
    v.step += speed * dt;
    if (v.step > stride * .5f) {
      v.step = 0;
      if (v.seen > .5f) step(index, f.vel, false);
      if (sounds_) sounds_->step(*world_, f.id, v.pos, v.seen > .5f || audible(v.pos));
    }
  }
  cues_.clear();
  Actor::Drive drive{f.act == Act::Dead || (onPage() && world_->def(f.def).flat) || f.clapper == Clapper::Moored ? glm::vec2(0) : f.vel, v.facing, f.castSlot >= 0};
  if (world_->def(f.def).music.exists() && f.act != Act::Dead) {        // stands, nods and plays with the beat
    constexpr float kNods = 28 * World::kStep;                          // seconds from one beat to the next in his clips
    drive.clock = std::max(0.f, (float(f.pulse) + ahead()) / float(world_->beat(f)) * kNods);
    if (f.playing() && f.stunned <= 0) drive.under = f.songSlot == Ult ? &k.grand : &k.play;
  }
  v.widens = f.still > 0 && f.stillWide > v.wide && v.wide > 0 ? .15f : std::max(0.f, v.widens - dt);
  v.wide = f.still > 0 ? f.stillWide : 0;
  if (v.widens > 0 && f.act != Act::Dead && f.stunned <= 0) drive.under = &k.play;
  v.actor.update(drive, v.held, adt, cues_);
  for (const Actor::Cue& c : cues_) perform(index, c);
}
void Game::perform(size_t index, const Actor::Cue& c) {
  FighterView& v = views_[index];
  const Fighter& f = world_->fighters()[index];
  if (shading_ && c.kind != Actor::Cue::SwapWeapon) return;
  switch (c.kind) {
    case Actor::Cue::SpawnProp: props_.spawn(*kit(index), c.move->spawns[size_t(c.index)].prop, f.id, f.castPoint, v.actor.facing()); break;
    case Actor::Cue::Glow: if (v.seen > .5f) effects_.aura(v.pos, c.move->glow); break;
    case Actor::Cue::SwapWeapon: v.held = c.index; break;
  }
}

// A boulder breaks on whatever it hits.
void Game::crumble(const Event& e, int kind) {
  if (!inView(e.pos) && e.fighter != me_ && e.other != me_) return;
  const Fighter& f = world_->fighters()[size_t(e.fighter)];
  for (int d : {f.def, f.self}) if (size_t(kind) < world_->def(d).things.size() && !world_->def(d).things[size_t(kind)].roll.empty()) {
    props_.wreck(*world_, content_, d, kind, e.fighter, e.pos, angleOf(e.dir));
    break;
  }
  effects_.rubble(e.pos, glm::vec2(e.dir.y, -e.dir.x), .7f, glm::vec3(.40f, .36f, .31f));
  effects_.thud(e.pos, .9f);
  camera_.shake(.35f * nearness(e.pos));
}
void Game::leave(const Event& e, int def, bool tribute) {
  const CharacterLook& look = content_.looks[size_t(std::max(0, def))];
  const Fighter& f = world_->fighters()[size_t(e.fighter)];
  if (def < 0 || look.model < 0 || !world_->def(def).summon.life) return;
  Remains r;
  r.pos = e.pos, r.team = f.team;
  const int clip = tribute && look.clips.tribute.clip >= 0 ? look.clips.tribute.clip : look.clips.death;
  r.length = clip >= 0 ? look.info[size_t(clip)].duration : .1f;
  r.instance.model = look.model, r.instance.clipA = clip;
  r.instance.transform = r.place = glm::scale(glm::rotate(glm::translate(glm::mat4(1), ground(e.pos)), angleOf(e.dir) + look.yaw, glm::vec3(0, 1, 0)), glm::vec3(look.scale));
  r.drop = hovers(f, -1);
  remains_.push_back(r);
  if (!inView(e.pos)) return;
  if (world_->def(def).wings) midges_.scatter(ground(e.pos, 1), 1.6f, 7), effects_.squash(e.pos, .78f, styleFor("vesna", EffectKind::AreaBurst, world_->def(def).color));
  else if (world_->def(def).summon.hover > 0) effects_.unwind(e.pos, styleFor("", EffectKind::Dash, world_->def(def).color), false);
  else effects_.thud(e.pos, world_->def(def).radius + .3f);
}
void Game::update(float dt, float alpha, glm::vec2 pointerNdc) {
  if (nextCharacter_ >= 0 && !match_ && content_.state(nextCharacter_) != Content::Ready::No && content_.state(nextOpponent_) != Content::Ready::No) {
    for (int i : {nextCharacter_, nextOpponent_}) if (std::string problem; !content_.prepare(i, problem)) logLine(problem);
    if (content_.looks[size_t(nextCharacter_)].model >= 0 && content_.looks[size_t(nextOpponent_)].model >= 0) {
      character_ = nextCharacter_, opponent_ = nextOpponent_;
      nextCharacter_ = nextOpponent_ = -1;
      newMatch();
    } else nextCharacter_ = nextOpponent_ = -1;
  }
  const float real = dt;                      // for the player's fighter, the camera and the display; `dt` is for the world around, see Lag
  dt = lag(dt, alpha);
  time_ += dt;
  hurt_ = std::max(0.f, hurt_ - real * 2.4f);
  effects_.detail(content_.renderer->quality() == Quality::Low ? .6f : 1.f);
  effects_.update(dt);
  wreckage_.update(*world_, effects_, dt);
  const auto& fighters = world_->fighters();
  const bool lifted = world_->phase() == Phase::RoundOver || fighters[me_].height > Fighter::kHigh || fighters[me_].rift > 0 || fighters[me_].act == Act::Dead || opening();
  fog_ += ((lifted ? 0.f : 1.f) - fog_) * damp(5, dt);
  watch(real);
  updateMiddle(dt);
  bitten_ = approach(bitten_, fighters[size_t(eye_)].act != Act::Dead && world_->phase() == Phase::Fighting && world_->bitten(fighters[size_t(eye_)]) ? 1.f : 0.f, dt / .3f);
  sand_ = 0;
  const float around = dt;
  for (size_t i = 0; i < fighters.size(); ++i) {
    const float dt = int(i) == me_ ? real : around, at = int(i) == me_ ? alpha : alpha_;
    const Fighter& f = fighters[i];
    FighterView& v = views_[i];
    if (world_->def(f.self).swarm.exists() || f.fly) swarm(i, dt);
    const bool visible = !(i < feints_.size() && feints_[i].hidden > 0) && !docked(fighters[size_t(me_)]) && (lifted || f.team == fighters[me_].team || world_->canSee(fighters[me_], f));
    v.seen = std::clamp(v.seen + (visible ? dt : -dt) / .12f, 0.f, 1.f);
    v.drowned = std::max(0.f, v.drowned - dt / 1.6f), v.dread = f.act == Act::Dead ? approach(v.dread, 0, dt * 3.2f) : approach(v.dread, float(world_->dread(f)), dt * (4 + 2 * std::abs(v.dread - float(world_->dread(f))))), v.gaze = std::max(0.f, v.gaze - dt / .5f);
    v.off *= std::exp(-13.f * dt), v.offTurn *= std::exp(-13.f * dt);
    v.pos = glm::mix(v.before, f.pos, at) + v.off + flickers(f);
    v.facing = lerpAngle(v.facingBefore, f.facing, at) + v.offTurn;
    if (v.def != f.def) { enter(i); if (const Kit* k = kit(i)) v.actor.begin(k->arrive, v.facing); }      // another form
    if (docked(f)) {                             // up in the sky for as long as its player chooses
      if (v.sky < 0) v.sky = 0, v.left = f.pos, v.leftFor = v.facing;
      v.sky += dt, v.castSlot = -1;
      if (v.actor.ready()) animateActor(i, dt);
      wing(i, dt);
      continue;
    }
    if (f.bay == Bay::Out) v.sky = -1;
    if (absent(f)) { v.castSlot = -1; continue; }
    if (f.act != Act::Dead) v.dead = -1;
    if (f.air > v.airFor || f.air <= 0) v.airFor = f.air;
    if (v.jump.on && f.castSlot == Dash && f.dashing) {
      const float t = saturate((f.castTime - (1 - alpha_) * World::kStep) / v.jump.length);
      v.up = std::max(0.f, glm::mix(v.jump.from, v.jump.to, t) + 4 * v.jump.high * t * (1 - t));
    } else if (f.gliding()) {
      v.up = glm::mix(v.highBefore > 0 ? v.highBefore : f.height, f.height, at), v.jump.on = false;
    } else {
      v.jump.on = false;
      v.up += ((f.perch > 0 ? props_.height(f.perch) : props_.rise(v.pos)) - v.up) * damp(f.act == Act::Dead ? 5.f : 18.f, dt);
    }
    v.vel = f.vel;
    const float speed = glm::length(f.vel);
    const bool wings = world_->def(f.def).wings && !world_->def(f.def).flat;
    v.taken = std::max(0.f, v.taken - dt / .38f);
    const glm::vec2 lean = wings ? banks(v, f, dt) : f.act == Act::Dead ? glm::vec2(0) : f.vel / std::max(speed, 1.f) * (f.dashing ? .3f : std::min(speed, 6.f) * .016f);
    v.lean += (lean - v.lean) * damp(14, dt);
    if (world_->def(f.def).flat) {               // level or upright and nothing in between, so nothing turns it slowly
      if (!(f.nose & 1)) v.side = (f.nose ? -kPi : kPi) / 2;
      v.climb = f.nose == 1 ? kPi / 2 : f.nose == 3 ? -kPi / 2 : 0.f;
    }
    v.jolt *= std::exp(-16.f * dt);
    for (int k = 0; k < 4; ++k) {
      const float step = std::min(dt, .1f) / 4;
      v.sway += (v.tilt * -240.f - v.sway * 21.f) * step, v.tilt += v.sway * step;
    }
    if (const float far = glm::length(v.tilt); far > .3f) v.tilt *= .3f / far;
    v.flash = std::max(0.f, v.flash - dt * 7);
    v.pelted = std::max(0.f, v.pelted - dt * 60);
    const float rage = f.act == Act::Dead ? 0.f : f.enraged ? .8f + .12f * std::sin(time_ * 5.5f) : f.rage * f.rage * .3f;
    v.glow += (rage - v.glow) * damp(f.enraged ? 9.f : 4.f, dt);
    if (f.enraged && f.act != Act::Dead && v.seen > .5f) effects_.rage(v.pos, 1, dt);
    v.appear = std::min(1.f, v.appear + dt / kAppear);
    v.health.hold = std::max(0.f, v.health.hold - dt);
    const float ratio = f.fly || world_->swarms(f) ? world_->bodyLeft(f) / world_->bodyOf(f.fly ? world_->fighters()[size_t(f.owner)] : f) : f.health / std::max(1.f, world_->most(f));
    if (v.health.chip < ratio) v.health.chip = ratio;
    else if (v.health.hold <= 0) v.health.chip = std::max(ratio, v.health.chip - dt * .9f);
    const float lying = v.dead;
    if (v.actor.ready()) animateActor(i, dt);
    else animate(i, dt);
    bear(i, dt), ail(i, dt);
    if (constexpr float kFalls = .72f; lying < kFalls && v.dead >= kFalls && v.seen > .5f && f.brain != Brain::Creature) effects_.thud(v.pos, .55f);
    effects_.anchor(f.id, v.pos);
    if (f.answer > v.answer && v.seen > .5f) effects_.glint(ground(v.pos + dirOf(v.facing) * .35f, 1.05f));      // the sword goes home
    v.answer = f.answer;
    if (f.dashing && v.seen > .5f && (f.hops > 0 || f.air <= 0)) {
      effects_.dashStreak(f.id, v.pos, v.dashDir, v.dashStyle, dt);
      v.streak += dt;
      if (v.streak > .045f && v.dashStyle.stuff != FxStyle::Dust && world_->def(f.def).summon.hover <= 0) { v.streak = 0; addGhost(i); }
    }
    threads(i, dt);
    if (world_->coils(f)) coil(i, dt);
    if (world_->heaves(f)) bell(i, dt, at);
    if (world_->def(f.def).hangar.exists()) wing(i, dt);
    if (f.castSlot >= 0 && f.castSlot != Dash && v.seen > .5f) {
      const AbilityDef& a = world_->casting(f);
      const EffectKind kind = a.effects.front().kind;
      const FxStyle style = styleFor(a.effects.front().fx, kind, {1, 1, 1});
      const bool magic = kind == EffectKind::MeleeCone || kind == EffectKind::Projectile || kind == EffectKind::Dash || kind == EffectKind::AreaBurst;
      if (f.castTime < a.effects.front().at && magic && !style.gun && style.stuff == FxStyle::Light)
        effects_.charge(v.pos, styleFor(a.effects.front().fx, a.effects.front().kind, world_->def(f.def).color), dt * (f.castSlot == Skill ? 1.f : .4f));
    }
  }
  if (const Fighter& own = fighters[size_t(me_)]; world_->def(own.def).music.exists()) {
    const bool rang = own.playing() && own.songChord;
    if (rang && !rang_) camera_.shake(.25f + .6f * world_->earned(own));        // the last chord
    rang_ = rang;
    song_.update(dt, *world_, own);
  }
  float swing = 0, pulse = 0;                             // of the loudest song around
  for (const Fighter& f : fighters) if (world_->def(f.def).music.exists()) {
    const FighterView& v = views_[size_t(f.id)];
    const float beat = float(world_->beat(f));
    const float since = std::fmod(float(f.pulse) + ahead(), beat) / beat;
    std::vector<glm::vec2> others;
    for (const Fighter& o : fighters) if (o.id != f.id && o.act != Act::Dead && views_[size_t(o.id)].seen > .5f) others.push_back(views_[size_t(o.id)].pos);
    choir_.update(dt, *world_, f.id, v.pos, risen(size_t(f.id)), since, v.seen, others, effects_);
    if (const float s = choir_.swing(f.id) * (.3f + .7f * nearness(v.pos)); s > swing) swing = s, pulse = (1 - since) * (1 - since);
  }
  effects_.sway(pulse, swing);
  midges(real);
  const float waits = world_->phase() == Phase::Countdown ? world_->phaseTime() : -1;
  if (waits > .12f && waited_ <= .12f) for (size_t i = 0; i < views_.size(); ++i) views_[i].manner.begin(i % 2 ? Gesture::Neck : Gesture::Ready);
  waited_ = waits;
  std::vector<Life::Walker> walkers;                      // only who is in sight
  for (size_t i = 0; i < fighters.size(); ++i) if (views_[i].seen > .5f && fighters[i].act != Act::Dead && !absent(fighters[i]) && !docked(fighters[i])) {
    walkers.push_back({views_[i].pos, fighters[i].vel});
    if (i < feints_.size()) for (int n = 0; n < kFeints; ++n) if (feints_[i].there[n] > .5f) walkers.push_back({feints_[i].walk[n].pos, feints_[i].walk[n].vel});
  }
  if (sounds_ && life_.scared()) sounds_->cue("scared", "crow", *life_.scared());
  life_.update(content_, *world_, views_[size_t(eye_)].pos, walkers, [&](glm::vec2 p) { return inView(p); }, content_.renderer->quality() == Quality::Low ? .6f : 1.f, dt);
  clockwork(dt), playhouse(dt);
  carried(dt);
  std::vector<glm::vec2> places;
  for (const FighterView& v : views_) places.push_back(v.pos);
  props_.update(dt, *world_, content_, places, effects_);
  rifts_.update(dt, *world_, riders(), effects_);
  hearing_ = approach(hearing_, !lifted && (fighters[size_t(me_)].hearing > 0 || blind()) ? 1.f : 0.f, dt / .45f);
  echo_ += dt;
  if (fighters[size_t(me_)].hearing > 0 && echo_ > 3.2f) echo_ = 0;
  for (Remains& r : remains_) if (r.drop > 0) r.instance.transform = glm::translate(glm::mat4(1), glm::vec3(0, r.drop * (1 - std::pow(saturate(r.age / .28f), 2.f)), 0)) * r.place;
  for (Remains& r : remains_) r.age += dt, r.instance.timeA = std::min(r.age, r.length * .999f), r.instance.dissolve = saturate((r.age - r.length) / kDissolve);
  std::erase_if(remains_, [](const Remains& r) { return r.age >= r.length + kDissolve; });
  dark_ = approach(dark_, !blind() && world_->def(fighters[size_t(me_)].def).beam.dark ? 1.f : 0.f, dt / .5f);
  hand_ = approach(hand_, fighters[size_t(me_)].stunned > 0 || fighters[size_t(me_)].act == Act::Dead ? 0.f : 1.f, dt / .12f);
  torn_ = std::max(0.f, torn_ - dt * 4.5f);
  insetAge_ += dt;
  if (const Thing* t = watched(); !t) watched_ = 0, through_ = false;
  else {
    if (const int last = cameras().back()->id; last > newest_) watched_ = newest_ = last, torn_ = 1, insetAge_ = 1;       // the one that has just been set up
    else if (t->id != watched_) watched_ = t->id, torn_ = 1, insetAge_ = 1;                                               // the one before is gone
  }
  for (const Projectile& p : world_->projectiles()) {
    const glm::vec3 color = world_->def(p.def >= 0 ? p.def : fighters[size_t(p.owner)].def).color;
    if ((p.owner != me_ && !inView(p.pos)) || hanging(p) || spent(p.id)) continue;      // what hangs has a picture of its own
    const FxStyle style = styleFor(p.effect.fx, EffectKind::Projectile, color);
    const ShotLook shot = shotOf(p);
    if (shot && shot.kit->edged == shot.model) {
      const glm::mat4 at = shotPlace(p, shot);
      std::vector<glm::vec3> along;
      for (const glm::vec3& q : shot.kit->edge) along.push_back(glm::vec3(at * glm::vec4(q, 1)));
      effects_.edge(p.owner, along, style, .75f, dt);
      const glm::vec3 middle = ground(shotPos(p), 1.1f);
      effects_.wheel(p.id, middle, p.radius + .35f, style, p.home, dt);
      if (glm::mat4 hand; p.home && views_[size_t(p.owner)].seen > .5f && content_.renderer->nodeTransform(fighterInstance(size_t(p.owner)), shot.kit->handNode, hand))       // hauled in on a thread
        for (const float slack : {.0f, .16f}) effects_.thread(glm::vec3(hand[3]), middle, style, .03f, slack, .8f);
    }
    if (p.effect.fx == "thimble_shell") effects_.shell(p.id, ground(shotPos(p), 1.1f), safeDir(p.vel, {0, 1}), style, dt);
    const glm::vec2 gun = p.sent ? glm::vec2(0, 1.15f) : muzzleOf(p.owner) + glm::vec2(0, views_[size_t(p.owner)].up);     // from up there it comes down on its way
    if (!p.level) {                                       // rises or falls, from the barrel onto its way
      const float now = p.travelled - (1 - alpha_) * World::kStep * glm::length(p.vel), high = std::max(.03f, p.height - p.climb * (p.travelled - now));
      const glm::vec2 at = shotPos(p);
      const float up = p.climb * glm::length(p.vel);
      if (glm::vec3 from; p.owner == me_ && inEyes() && eyes_.muzzle(*content_.renderer, from)) {
        if (now < 1.1f) continue;
        const glm::vec3 off = (from - (ground(me().pos, eyes_.camera().eye.y) + ground(safeDir(p.vel, {0, 1}), p.climb) * glm::distance(me().pos, glm::vec2(from.x, from.z)))) * (1 - saturate((now - 1) / 7));
        effects_.projectile(p.id, at + glm::vec2(off.x, off.z), p.vel, p.radius, std::max(.03f, high + off.y), style, dt, !p.effect.model.empty() || shot, up);
      } else if (now >= gun.x) effects_.projectile(p.id, at, p.vel, p.radius, glm::mix(gun.y, high, saturate((now - gun.x) / 4.f)), style, dt, !p.effect.model.empty() || shot, up);
      continue;
    }
    if (style.gun && p.travelled < gun.x) continue;      // still inside the barrel
    if (warping(p, style, glm::mix(gun.y, 1.15f, saturate((p.travelled - gun.x) / 3.f)), dt)) continue;
    effects_.projectile(p.id, shotPos(p), p.vel, p.radius, glm::mix(gun.y, 1.15f, saturate((p.travelled - gun.x) / 5.f)), style, dt, !p.effect.model.empty() || shot);
    if (size_t(p.owner) < feints_.size()) for (int n = 0; n < kFeints; ++n)
      if (const auto at = astray(p, n)) effects_.projectile(kFeintKey * (n + 1) + p.id, glm::vec2(*at), dirOf(angleOf(p.vel) + at->z) * glm::length(p.vel), p.radius, 1.15f, style, dt, !p.effect.model.empty() || shot);
  }
  for (const Lob& l : world_->lobs())
    if (l.owner == me_ || inView(l.pos())) effects_.thrown(l.id, lobPos(l), l.effect.burn > 0, !l.landed(), dt);
  for (const Zone& z : world_->zones())
    if (z.owner == me_ || inView(z.pos)) effects_.fire(z.pos, z.radius, saturate((z.life - z.age) / .7f), dt);
  for (const Thing& t : world_->things()) {
    const ThingDef& d = world_->kind(t);
    if (t.gone || t.age < d.arm || (t.owner != me_ && !inView(t.pos))) continue;
    if (d.pull > 0) {
      const FxStyle style = styleFor("", EffectKind::AreaBurst, world_->def(t.def).color);
      effects_.whirlpool(t.pos, d.area * t.extent.size, style, saturate((t.age - d.arm) / .25f), dt);
      for (size_t i = 0; i < fighters.size(); ++i)
        if (const Fighter& o = fighters[i]; o.team != t.team && o.act != Act::Dead && !o.up() && views_[i].seen > .5f && glm::distance(o.pos, t.pos) < d.area * t.extent.size && world_->clearSight(o.pos, t.pos)) effects_.caught(t.pos, views_[i].pos, style);
    }
  }
  for (const Echo& x : world_->echoes()) effects_.anchor(kEchoKey + x.id, x.pos());
  for (Ghost& g : ghosts_) g.age += dt;
  std::erase_if(ghosts_, [](const Ghost& g) { return g.age >= (g.life > 0 ? g.life : kGhostLife); });
  // The view follows the player and the pointer only. Opponents never pull at it, or it would move by itself whenever one comes near.
  glm::vec2 lean(0);
  const glm::vec2 eye = views_[size_t(eye_)].pos;
  if (world_->matchOver() && !replaying()) {  // the camera goes to whoever is left
    int last = -1;
    for (const Fighter& f : fighters) if (f.brain != Brain::Creature && f.act != Act::Dead && (last < 0 || f.id == me_)) last = f.id;
    if (last >= 0) lean = views_[size_t(last)].pos - eye;
    close_ += dt;
    camera_.setZoom(zoom_ * (1 + .55f * smooth(close_ / 2.6f)));
  }
  if (opening() && !entered_ && world_->phaseTime() > -.48f * World::kOpening) {        // now it is this player's turn to come in
    entered_ = true;
    if (const Kit* k = kit(size_t(me_))) views_[size_t(me_)].actor.begin(k->enter, views_[size_t(me_)].facing);
  }
  if (const int v = victor(); v >= 0 && !posed_) {
    posed_ = true;
    if (const Kit* k = kit(size_t(v))) views_[size_t(v)].actor.begin(k->enter, views_[size_t(v)].facing);
  }
  // While a song is played the lanes of its notes stand in the lower middle of the screen, so the view moves down for whoever plays to be seen above them.
  playing_ = approach(playing_, me().playing() && eye_ == me_ && !world_->matchOver() ? 1.f : 0.f, real * 1.8f);
  if (constexpr float kAbove = 1.35f, kWider = .07f; !world_->matchOver()) lean += glm::vec2(0, kAbove * smooth(playing_)), camera_.setZoom(zoom_ * (1 - kWider * smooth(playing_)));
  const Fighter& followed = fighters[size_t(eye_)];
  const float top = world_->def(followed.def).glide.height, high = followed.rift > 0 ? top : followed.gliding() ? views_[size_t(eye_)].up : 0.f;
  camera_.flatten(onPage());
  if (onPage()) wreckage_.page(content_, *world_);
  if (camera_.flat()) camera_.climb(0, 0);
  else camera_.climb(high, eye_ == me_ && followed.posting > 0 && followed.charted ? 1.f : top > 0 ? smooth((high / top - .1f) / .6f) : 0.f);        // all of the arena from up there, and closer and closer on the way down
  camera_.update(real, eye, lean, (padded_ ? padLook() * glm::vec2(1, -1) : pointerNdc) * (eye_ == me_ ? 1.f : .3f));
  see(real);
  hud_.update(real, *world_, me_, lied());
  if (glm::vec2 at; camera_.project(ground(views_[size_t(me_)].pos), {1, 1}, at)) left_ = at.x < .44f || (left_ && at.x < .56f);
  if (sounds_) sounds_->frame(*world_, me_, eye, out_ < .5f ? eyes_.right() : glm::vec2(1, 0), real, ahead(), [&](glm::vec2 p) { return inView(p); });
}

// Out of the eyes while the player's fighter stands, up into the air once it has fallen.
void Game::see(float dt) {
  const Fighter& f = me();
  if (!world_->def(f.def).eyes.exists()) { out_ = 1, camera_.release(); return; }
  camera_.release();
  if (inEyes() || opening()) {
    out_ = 0;
    eyes_.update(*world_, f, views_[size_t(me_)].pos, risen(size_t(me_)), dt);
    if (!opening()) camera_.use(eyes_.camera());
    return;
  }
  out_ = victor() >= 0 || eye_ != me_ ? 1.f : std::min(1.f, out_ + dt / 1.1f);
  if (out_ >= 1) return;
  const Camera from = eyes_.camera(), to = camera_.camera();
  const float k = smooth(out_);
  Camera c = to;
  c.eye = glm::mix(from.eye, to.eye, k), c.target = glm::mix(from.eye + (from.target - from.eye) * .4f, to.target, smooth(out_ * 1.6f)), c.fovY = glm::mix(from.fovY, to.fovY, k), c.nearZ = glm::mix(from.nearZ, to.nearZ, k), c.farZ = 170;
  camera_.use(c);
}
// From the inside: nothing has to be see-through, of the own body only the shadow is there, and those a stake has found show through the walls.
void Game::emitEyes(FrameScene& scene) const {
  for (Instance& i : scene.instances) i.seeThrough = false;
  scene.vision.strength = 0;
  if (out_ > 0) return;
  for (size_t i = 0; i < views_.size(); ++i) {
    const Fighter& f = world_->fighters()[i];
    if (int(i) == me_ || absent(f) || f.act == Act::Dead || f.shown <= 0 || views_[i].seen <= 0 || f.team == me().team || world_->clearSight(me().pos, f.pos)) continue;
    Instance body = fighterInstance(i);
    body.castShadow = false, body.throughWalls = true, body.rim = glm::vec3(1.f, .30f, .12f) * (.75f + .25f * std::sin(time_ * 7)) * views_[i].seen;
    scene.instances.push_back(body);
    const size_t at = scene.instances.size() - 1;
    views_[i].actor.holding(scene.instances, int(at), f.hand);
    for (size_t n = at + 1; n < scene.instances.size(); ++n) scene.instances[n].castShadow = false, scene.instances[n].throughWalls = true, scene.instances[n].rim = body.rim;
  }
  eyes_.emit(scene, size_t(me_) < worn_.size() ? dyeOf(worn_[size_t(me_)].dye) : 0);
}

int Game::weaponIn(const Fighter& f) const {
  const int after = world_->def(f.def).choices(Attack);
  const Kit* k = content_.kits[size_t(f.def)].get();
  return f.swapped && k && k->weapons.size() > size_t(after) ? after : f.pick[Attack];
}
bool Game::warping(const Projectile& p, const FxStyle& style, float height, float dt) {
  const std::string& fx = p.effect.fx;
  const glm::vec3 at = ground(shotPos(p), height);
  const glm::vec3 violet = styleFor("portal", EffectKind::Projectile, {1, 1, 1}).color;
  if (fx == "canister") effects_.canister(p.id, at, p.vel, style, dt);
  else if (fx == "displacer") effects_.orb(p.id, at, p.vel, p.radius * 1.15f, style, style.color, 1, dt);
  else if (fx == "critical_mass") {
    const float grown = saturate(p.travelled / 1.6f);
    effects_.orb(p.id, at, p.vel, p.radius * 1.5f * (.45f + .55f * grown) * (p.warped ? 1.22f : 1.f), style, violet, p.warped ? 1.f : 0.f, dt);
  } else return false;
  return true;
}
glm::vec2 Game::muzzleOf(int fighter) const {
  const Fighter& f = world_->fighters()[size_t(fighter)];
  if (const Kit* k = kit(size_t(fighter)); k && k->weapons.size() > 1 && size_t(views_[size_t(fighter)].held) < k->weapons.size())
    if (const ModelId gun = k->weapons[size_t(views_[size_t(fighter)].held)].model; gun >= 0) return {.7f + content_.renderer->info(gun).boundsMax.z, 1.35f};
  return clipsOf(f).muzzle;
}
Game::ShotLook Game::shotOf(const Projectile& p) const {
  for (const Fighter& f : world_->fighters()) {        // whoever sent it: a mirror may have made it somebody else's
    const Kit* k = content_.kits[size_t(f.self)].get();
    if (!k) continue;
    const CharacterDef& d = world_->def(f.self);
    for (size_t i = 0; i < k->weapons.size() && int(i) < d.choices(Attack); ++i)
      if (k->weapons[i].fire.shot >= 0 && d.ability(Attack, int(i)).effects.front().fx == p.effect.fx) return {&k->weapons[i].fire, k->weapons[i].fire.shot, k};
    for (size_t i = 0; i < k->weapons.size() && int(i) < d.choices(Attack); ++i)
      if (const auto& last = d.ability(Attack, int(i)).last; k->weapons[i].fire.lastShot >= 0 && !last.empty() && last.front().fx == p.effect.fx) return {&k->weapons[i].fire, k->weapons[i].fire.lastShot, k};
    for (int s = Skill; s < kInputSlots; ++s) for (int i = 0; i < d.choices(s); ++i) {
      const AbilityDef& a = d.ability(s, i);
      if (const Move* m = k->ability(a.id); m && m->shot >= 0 && std::any_of(a.effects.begin(), a.effects.end(), [&](const Effect& e) { return e.fx == p.effect.fx; })) return {m, m->shot, k};
    }
  }
  return {};
}
glm::mat4 Game::shotPlace(const Projectile& p, const ShotLook& look) const {
  const float up = p.sent || p.home ? 0.f : views_[size_t(p.owner)].up * (1 - saturate(p.travelled / 5.f));
  const float spin = look.move->shotSpin * (p.travelled - (1 - alpha_) * World::kStep * glm::length(p.vel));      // as smooth as its way
  const glm::mat4 m = glm::rotate(glm::translate(glm::mat4(1), ground(shotPos(p), 1.1f + up)), angleOf(p.vel) + spin, glm::vec3(0, 1, 0));
  return glm::scale(m, glm::vec3(look.move->shotScale)) * look.move->shotPose;
}
// The end of the staff in its left hand.
glm::vec3 Game::tipOf(size_t index) const {
  const FighterView& v = views_[index];
  glm::mat4 m;
  if (const Kit* k = kit(index); k && k->source >= 0 && content_.renderer->nodeTransform(fighterInstance(index), k->source, m)) return glm::vec3(m * glm::vec4(0, .5f, 0, 1));
  return ground(v.pos + dirOf(v.facing) * .9f, 1.2f);
}
// What burns on a fighter: the edge of the blade in the hand, the beam that is on, the line it pulls itself along, and the strength it holds back.
void Game::threads(size_t index, float dt) {
  const Fighter& f = world_->fighters()[index];
  const FighterView& v = views_[index];
  const Kit* k = kit(index);
  if (v.seen > .5f && f.act != Act::Dead && f.rooted > 0)
    for (const Status& s : f.lasting) if (world_->lasting(s.kind).id == "snagged")
      effects_.bound(v.pos, styleFor("", EffectKind::MeleeCone, world_->def(world_->fighters()[size_t(std::max(0, int(s.by)))].def).color), saturate(f.rooted / .2f));
  if (const float held = world_->anchored(f); held > 0 && v.seen > .5f && f.act != Act::Dead) {
    FxStyle hexed;
    hexed.color = kHexed;
    effects_.bound(v.pos, hexed, .8f * saturate(held / .3f));
  }
  if (!k || v.seen <= .5f || f.act == Act::Dead) return;
  const FxStyle style = styleFor("", EffectKind::MeleeCone, world_->def(f.def).color);
  const bool blade = k->edged >= 0 && size_t(v.held) < k->weapons.size() && k->weapons[size_t(v.held)].model == k->edged && !v.actor.bare();
  const std::optional<Effect> beam = world_->beam(f);
  const Effect* web = nullptr;
  if (f.castSlot == Dash) for (const Effect& e : world_->castEffects(f)) if (e.web) web = &e;
  const Effect* wound = nullptr;                 // a beam that is still gathering
  if (f.castSlot >= 0) for (const Effect& e : world_->castEffects(f)) if (e.kind == EffectKind::Beam && f.castTime < e.at) wound = &e;
  if (!blade && !beam && !wound && !web && f.ward <= 0) return;
  const Instance body = fighterInstance(index);
  const auto from = [&](int node, glm::vec3 at) { glm::mat4 m; return node >= 0 && content_.renderer->nodeTransform(body, node, m) ? glm::vec3(m * glm::vec4(at, 1)) : ground(v.pos + dirOf(v.facing) * .6f, 1.2f); };
  const float full = f.charging > 0 && f.chargeSlot >= 0 ? saturate(f.charging / std::max(.01f, world_->ability(f, f.chargeSlot).charge.full)) : 0.f;
  if (blade) {
    std::vector<glm::vec3> along;
    for (const glm::vec3& q : k->edge) along.push_back(from(k->handNode, q + k->weapons[size_t(v.held)].offset));
    effects_.edge(f.id, along, style, std::max(full, f.guard > 0 ? .6f : 0.f), dt);
    if (full > 0) effects_.gather(along[along.size() / 2], style, full, dt);
  }
  if (beam) {
    const float since = f.castTime - beam->at, strength = saturate(since / .12f + .2f) * saturate((beam->duration - since) / .1f);
    const float angle = angleOf(f.castDir), far = world_->ray(f.pos, f.castDir, beam->range, beam->radius, f.team);
    const glm::vec3 at = tipOf(index);
    effects_.lance(at, ground(v.pos + dirOf(angle) * std::max(.8f, far), .95f), style, beam->radius * .7f, strength, dt);
    camera_.shake((f.id == me_ ? .05f : .02f) * nearness(f.pos));
  }
  if (wound) effects_.windUp(tipOf(index), ground(v.pos + f.castDir * std::max(.8f, world_->ray(f.pos, f.castDir, wound->range * world_->extent(f, f.castSlot).range, .05f, f.team)), .95f), style, saturate(f.castTime / wound->at), dt);
  if (web) {
    const glm::vec3 to = ground(f.castPoint, .25f), at = from(k->source, glm::vec3(0));
    const float shot = saturate((f.castTime + .02f) / .06f), slack = f.dashing ? 0.f : .12f;
    for (const float off : {-.13f, 0.f, .13f}) effects_.thread(at, glm::mix(at, to + glm::vec3(off * 2, std::abs(off) * -1.2f, off), shot), style, off == 0 ? .045f : .02f, slack + std::abs(off), .9f);
  }
  if (f.ward > 0) effects_.ward(v.pos, f.wardReach, style, dt);
}
const ClipSet& Game::clipsOf(const Fighter& f) const {
  const CharacterLook& look = content_.looks[size_t(f.def)];
  return f.swapped ? look.swapped : f.enraged ? look.raged : look.clips;
}
glm::vec2 Game::shotPos(const Projectile& p) const {
  glm::vec2 before = p.pos - p.vel * World::kStep;
  for (const ShotBefore& s : shotsBefore_) if (s.id == p.id) before = s.pos;
  return glm::mix(before, p.pos, alpha_);
}
float Game::risen(size_t index) const {
  const Fighter& f = world_->fighters()[index];
  const FighterView& v = views_[index];
  if (f.aloft() || f.castSlot == Ult) if (const float down = Rifts::sunk(*world_, f); f.aloft() || down > 0) return v.up - down;
  if (f.air <= 0 || v.airFor <= 0 || v.jump.on || f.perch != 0 || (!v.actor.ready() && content_.looks[size_t(f.def)].clips.leaps)) return v.up;       // this model has no leap of its own
  const float t = 1 - (f.air + (1 - alpha_) * World::kStep) / v.airFor;
  return v.up + std::max(0.f, (v.actor.ready() ? 4 * kSprung : 2.f) * t * (1 - t));
}
Instance Game::fighterInstance(size_t index) const {
  const Fighter& f = world_->fighters()[index];
  const FighterView& v = views_[index];
  const CharacterLook& look = content_.looks[size_t(f.def)];
  Instance i;
  i.model = look.model;
  if (index < worn_.size()) i.dye = dyeOf(worn_[index].dye);
  i.blink = v.dead >= 0 ? saturate(v.dead / .35f) : blinking(time_, uint32_t(f.id));      // whoever falls shuts their eyes
  float up = risen(index) + hovers(f, v.dead);
  if (v.actor.ready()) up += v.actor.height();
  const float large = v.coils.exists() ? v.coils.head : int(index) == me_ && world_->swarms(f) && !posing() ? 1.16f : 1;      // its player has to find it among the others
  if (v.coils.exists()) up += v.coils.rise;
  glm::mat4 m = glm::translate(glm::mat4(1), ground(v.pos + v.jolt, up));
  const bool page = world_->def(f.def).flat && onPage(), wings = world_->def(f.def).wings && !world_->def(f.def).flat;
  const glm::vec2 over = page ? glm::vec2(0) : v.lean + v.tilt;
  if (wings) m = glm::translate(glm::translate(glm::mat4(1), drifts(f, v)) * m, glm::vec3(0, 1.12f * look.scale, 0));      // it turns about itself, in the air, and not about its place on the ground
  if (float l = glm::length(over); l > 1e-3f) m = glm::rotate(m, l, glm::vec3(over.y / l, 0, -over.x / l));
  if (wings) {
    if (f.castSlot == Skill && v.dead < 0 && !world_->castEffects(f).empty()) { const float full = saturate(f.castTime / std::max(.05f, world_->castEffects(f).front().at)); m = glm::scale(m, glm::vec3(1 + .42f * full * full + .05f * full * std::sin(time_ * 85))); }      // about to burst
    m = glm::translate(m, glm::vec3(0, -1.12f * look.scale, 0));
  }
  if (v.actor.ready()) {
    i.transform = glm::scale(glm::rotate(m, (page ? v.side : v.actor.facing()) + look.yaw, glm::vec3(0, 1, 0)), glm::vec3(look.scale * large));
    if (page)                                  // where there is no height, up the page is up
      i.transform = glm::translate(glm::rotate(glm::translate(i.transform, glm::vec3(0, 1.05f, 0)), -v.climb, glm::vec3(1, 0, 0)), glm::vec3(0, -1.05f, 0));
    if (v.coils.exists()) i.glow = v.coils.glow;
    v.actor.pose(i);
    v.manner.apply(i);
    if (const Kit* k = kit(index); k && k->bell.clapper >= 0) v.pendulum.hold(*k, i);
    return i;
  }
  i.transform = glm::scale(glm::rotate(m, v.facing + v.legs + look.yaw, glm::vec3(0, 1, 0)), glm::vec3(look.scale));
  i.twist = -v.legs;
  v.anim.apply(i);
  if (world_->def(f.def).rage.exists()) i.glow = v.glow;
  if (const ClipSet& clips = clipsOf(f); v.running > .01f && clips.run >= 0)
    i.clipLegs = clips.run, i.timeLegs = v.stride, i.legs = v.running;
  if (v.legsClip >= 0) i.clipLegs = v.legsClip, i.timeLegs = v.legsTime, i.legs = 1;
  v.manner.apply(i);
  return i;
}
std::vector<Rifts::Body> Game::riders() const {
  std::vector<Rifts::Body> all(views_.size());
  for (size_t i = 0; i < all.size(); ++i) {
    const FighterView& v = views_[i];
    const Fighter& f = world_->fighters()[i];
    if (absent(f) || !kit(i)) continue;
    all[i] = {kit(i), v.pos, v.up, v.facing, v.seen, f.gliding() ? fighterInstance(i).transform : glm::mat4(1), colorOf(f)};
  }
  return all;
}
void Game::addGhost(size_t index) {
  if (ghosts_.size() >= kMaxGhosts) return;
  Ghost g;
  g.instance = fighterInstance(index);
  const Fighter& f = world_->fighters()[index];
  const glm::vec3 c = styleFor("", EffectKind::Dash, world_->def(f.def).color).color;
  g.instance.tint = glm::vec4(glm::mix(c, glm::vec3(1), .5f), 1);
  g.instance.castShadow = false;
  ghosts_.push_back(g);
}

float Game::clearDistance(glm::vec2 from, glm::vec2 dir, float range, float radius) const {
  if (!world_->blocked(from, from + dir * range, radius)) return range;
  float lo = 0, hi = range;
  for (int i = 0; i < 10; ++i) { float mid = (lo + hi) / 2; (world_->blocked(from, from + dir * mid, radius) ? hi : lo) = mid; }
  return lo;
}
glm::vec3 Game::lobPos(const Lob& l) const {
  const float t = l.flight > 0 ? saturate((l.time - (1 - alpha_) * World::kStep) / l.flight) : 1.f, far = glm::distance(l.from, l.to);
  return ground(glm::mix(l.from, l.to, t), glm::mix(1.35f, .07f, t) + (.5f + .16f * far) * 4 * t * (1 - t));
}
void Game::echoes(FrameScene& scene) const {
  for (const Echo& x : world_->echoes()) {
    const float t = x.time - (1 - alpha_) * World::kStep;
    if (t < -kEchoWait || (x.owner != me_ && !inView(x.pos()))) continue;
    const Fighter& f = world_->fighters()[size_t(x.owner)];
    const CharacterLook& look = content_.looks[size_t(f.def)];
    const ClipSet::Action& cut = look.raged.ability[Dash];
    const float along = saturate(t / x.duration);
    Instance i;
    i.model = look.model;
    i.transform = glm::rotate(glm::translate(glm::mat4(1), ground(glm::mix(x.from, x.to, along))), angleOf(safeDir(x.to - x.from, {0, 1})) + look.yaw, glm::vec3(0, 1, 0));
    i.transform = glm::scale(i.transform, glm::vec3(look.scale));
    i.clipA = cut.clip; i.timeA = std::min(.8f * along + .1f, .999f) * cut.duration;
    i.tint = glm::vec4(.42f, .17f, .13f, .62f * saturate((t + kEchoWait) / kEchoWait) * (1 - .6f * along * along));
    i.rim = glm::vec3(.34f, .10f, .05f);
    i.castShadow = false;
    scene.instances.push_back(i);
  }
}
// Seeing by ear: a light wherever a sound was made. Warm on those who are lit, pale otherwise. Whoever is hunted that way sees rings on the
// ground where the hunter has just heard something.
void Game::hearing(FrameScene& scene) const {
  const Fighter& me = world_->fighters()[size_t(me_)];
  scene.hearing.strength = hearing_ * .967f;
  scene.hearing.pulse = echo_;
  scene.vision.strength *= 1 - hearing_;                    // the lights show the ground they fall on, also behind walls
  const std::vector<Noise>& all = world_->noises();
  for (size_t i = all.size(); i-- > 0;) {                   // the latest first: only so many fit
    const Noise& n = all[i];
    const float age = n.age + (alpha_ - 1) * World::kStep, left = saturate(1 - age / n.life);
    if (n.owner >= 0 && world_->fighters()[size_t(n.owner)].team == me.team) {
      if (n.body && hearing_ <= 0) scene.decals.push_back({DecalShape::Ring, n.pos, 0, {.5f + 1.6f * n.loud * (1 - left), .045f}, glm::vec4(.62f, .60f, .56f, .42f * left), 1});
      continue;
    }
    if (hearing_ <= 0 || !world_->hears(me, n)) continue;
    const float k = saturate(age * 14) * left * left, seed = std::fmod(std::abs(n.pos.x * 7.31f + n.pos.y * 3.17f), 40.f);
    scene.hearing.sounds.push_back({ground(n.pos, .9f), (n.lit ? 2.6f : 2.1f) * n.loud * (1 + .35f * age), (n.lit ? glm::vec3(1.f, .78f, .44f) : glm::vec3(.72f, .78f, .82f)) * k, seed});
  }
}
// Every square of a board is a slab that lights up: an outline first, which fills until it opens. There are two pictures, the edge
// and the carving inside it. Where an order would send a piece, only the edges show.
void Game::squares(FrameScene& scene) const {
  const auto& fighters = world_->fighters();
  const auto slab = [&](glm::vec2 at, float size, glm::vec3 color, float edge, float carving) {
    if (content_.art.squareEdge < 0 || content_.art.squareCarving < 0) { scene.decals.push_back({DecalShape::Line, at - glm::vec2(size * .5f, 0), angleOf({1, 0}), {size, size}, glm::vec4(color, .3f * edge + .3f * carving), 1}); return; }
    if (edge > .01f) scene.decals.push_back({DecalShape::Picture, at, 0, {size * .5f, 0}, glm::vec4(color, edge), 1, content_.art.squareEdge});
    if (carving > .01f) scene.decals.push_back({DecalShape::Picture, at, 0, {size * .5f, 0}, glm::vec4(color, carving), 1, content_.art.squareCarving});
  };
  for (const Board& b : world_->boards()) {
    if (b.owner != me_ && !inView(b.pos)) continue;
    const glm::vec3 team = teamColor(b.team), light = glm::mix(team, world_->def(fighters[size_t(b.owner)].def).color, b.team == fighters[size_t(me_)].team ? .75f : .10f) * 1.5f;
    const float now = b.age + (alpha_ - 1) * World::kStep;
    for (int n = 0; n < Board::kCells; ++n) {
      if (!b.has(n)) continue;
      const float since = now - b.opens(n), left = b.effect.open - since;
      if (left <= 0) continue;
      const float warn = saturate(1 + since / std::max(.12f, b.effect.fuse)), pop = since >= 0 ? std::exp(-since * 7) : 0.f, fade = saturate(left / .35f);
      const float breath = .86f + .14f * std::sin(time_ * 3 + float(b.ring(n)) * 1.3f);
      slab(b.cell(n), b.effect.size * (.97f + .10f * pop), light * (1 + 1.6f * pop), fade * (since < 0 ? .30f + .45f * warn : .95f), since < 0 ? .22f * warn * warn : fade * (.62f * breath + .38f * pop));
    }
  }
  const Fighter& me = fighters[size_t(me_)];
  if (me.act == Act::Dead || !world_->commands(me.def)) return;
  const glm::vec2 goal = padded_ ? orderAt_ : aim_;
  if (const Thing* t = world_->piece(me, goal)) {
    const ThingDef& d = world_->kind(*t);
    const glm::vec2 to = world_->bound(*t, goal), way = to - t->pos;
    const glm::vec3 color(.42f, .62f, .52f);
    if (const float far = glm::length(way); far > d.radius + .5f) scene.decals.push_back({DecalShape::Line, t->pos + way / far * (d.radius + .2f), angleOf(way), {far - d.radius - .2f, .05f}, glm::vec4(color, .32f), 1});
    scene.decals.push_back({DecalShape::Ring, to, 0, {d.radius + .1f, .05f}, glm::vec4(color, .55f), 1});
    if (input_.grow || input_.hold[Skill] || ordering_ >= 0)
      for (const Effect& e : d.effects) if (e.kind == EffectKind::Squares) {
        const Board b{0, me_, me.team, -1, to, 0, scaled(e, t->extent), 0, 0};
        for (int n = 0; n < Board::kCells; ++n) if (n / Board::kReach < e.lines && b.ring(n) <= e.reach) slab(b.cell(n), b.effect.size * .95f, color, .35f, 0);
      }
  }
}
void Game::throws(FrameScene& scene) const {
  const auto& fighters = world_->fighters();
  for (const Projectile& p : world_->projectiles()) {
    if (spent(p.id)) continue;
    if (const ShotLook shot = shotOf(p); shot && (p.owner == me_ || inView(p.pos))) {
      Instance i;
      i.model = shot.model;
      i.transform = shotPlace(p, shot), i.fromAbove = true;
      if (p.sent > 0 || p.effect.wielded) i.rim = teamColor(p.team) * .4f;
      if (p.effect.wielded) scene.decals.push_back({DecalShape::Ring, shotPos(p), 0, {p.radius + .35f, .05f}, glm::vec4(teamColor(p.team), .7f), 1});
      scene.instances.push_back(i);
      if (size_t(p.owner) < feints_.size()) for (int n = 0; n < kFeints; ++n) if (const auto at = astray(p, n)) {      // and those of the copies
        Instance copy = i;
        copy.transform = glm::rotate(glm::translate(glm::mat4(1), ground(glm::vec2(*at))), at->z, glm::vec3(0, 1, 0)) * glm::translate(glm::mat4(1), -ground(shotPos(p))) * i.transform;
        scene.instances.push_back(copy);
      }
      continue;
    }
    if (p.effect.index >= 0 && (p.effect.brittle || p.effect.bounces > 0)) {      // a thing on its way to where it will stand
      const Kit* k = content_.kits[size_t(p.def >= 0 ? p.def : fighters[size_t(p.owner)].self)].get();
      if (!k || size_t(p.effect.index) >= k->things.size() || (p.owner != me_ && !inView(p.pos))) continue;
      const glm::vec2 at = shotPos(p);
      const ThingLook& look = k->things[size_t(p.effect.index)];
      const float way = p.travelled - (1 - alpha_) * World::kStep * glm::length(p.vel);
      scene.instances.push_back(p.effect.brittle ? Props::tumbling(look, *content_.renderer, at, safeDir(p.vel, {0, 1}), way) : Props::rolling(look, at, angleOf(p.vel), p.travelled / std::max(1.f, glm::length(p.vel))));
      scene.decals.push_back({DecalShape::Ring, at, 0, {p.radius + .2f, .06f}, glm::vec4(teamColor(p.team), .9f), 1});
      scene.decals.push_back({DecalShape::Arrow, at + safeDir(p.vel, {0, 1}) * (p.radius + .3f), angleOf(p.vel), {1.f, .5f}, glm::vec4(teamColor(p.team), .55f), 1});
      continue;
    }
    const auto model = p.effect.model.empty() ? content_.thrown.end() : content_.thrown.find(p.effect.model);
    if (model == content_.thrown.end() || (p.owner != me_ && !inView(p.pos))) continue;
    Instance i;
    i.model = model->second;
    i.transform = glm::rotate(glm::translate(glm::mat4(1), ground(shotPos(p), 1.05f)), angleOf(p.vel), glm::vec3(0, 1, 0));
    i.transform = glm::scale(glm::rotate(i.transform, p.travelled * 2.4f, glm::vec3(0, 0, 1)), glm::vec3(1.7f));    // turns about its own length
    i.fromAbove = true;
    i.glow = .25f; i.rim = teamColor(p.team) * .3f;
    scene.instances.push_back(i);
  }
  for (const Lob& l : world_->lobs()) {
    if (l.owner != me_ && !inView(l.pos())) continue;
    const glm::vec3 p = lobPos(l), team = teamColor(l.team);
    const float left = saturate(l.time / (l.flight + l.effect.fuse));
    const float reach = l.effect.blind > 0 ? .7f : l.effect.radius;     // a flash reaches so far that its full circle would only confuse
    scene.decals.push_back({DecalShape::Ring, l.to, 0, {reach, .06f}, glm::vec4(team, .85f), 1});
    scene.decals.push_back({DecalShape::Disc, l.to, 0, {reach, 0}, glm::vec4(team, .32f), left});
    const auto model = content_.thrown.find(l.effect.model);
    if (model == content_.thrown.end()) { scene.particles.push_back({p, .14f, glm::vec4(1.f, .9f, .7f, 1), 0, {}}); continue; }
    Instance i;
    i.model = model->second;
    const glm::vec2 dir = safeDir(l.to - l.from, {0, 1});
    const float spin = l.landed() ? 0.f : l.time * 13;
    i.transform = glm::rotate(glm::rotate(glm::translate(glm::mat4(1), p), angleOf(dir), glm::vec3(0, 1, 0)), spin + (l.landed() ? 1.5f : 0.f), glm::vec3(1, 0, 0));
    i.transform = glm::scale(i.transform, glm::vec3(1.7f));             // a little larger than life, or nobody would see it from up here
    if (l.landed() && std::fmod(l.time, .16f) < .08f) i.flash = glm::vec3(.6f, .16f, .08f);
    scene.instances.push_back(i);
  }
  for (const Zone& z : world_->zones()) {
    if (z.owner != me_ && !inView(z.pos)) continue;
    const float k = saturate((z.life - z.age) / .7f) * saturate(z.age / .15f);
    scene.decals.push_back({DecalShape::Disc, z.pos, 0, {z.radius, 0}, glm::vec4(.10f, .035f, .012f, .75f * k), 1});
    scene.decals.push_back({DecalShape::Ring, z.pos, 0, {z.radius, .06f}, glm::vec4(teamColor(z.team), .8f * k), 1});
  }
  // The sniper's laser warns whoever it points at.
  for (size_t n = 0; n < fighters.size(); ++n) {
    const Fighter& f = fighters[n];
    const FighterView& v = views_[n];
    if (!f.swapped || f.shots <= 0 || f.act == Act::Dead || v.seen <= .5f || f.castSlot == world_->def(f.def).swap.slot || (f.castSlot == Dash && !world_->def(f.def).abilities[AltAttack].inLeap)) continue;
    const glm::vec2 dir = int(n) == me_ ? safeDir(aim_ - v.pos, dirOf(v.facing)) : dirOf(v.facing);
    const float reach = clearDistance(v.pos, dir, world_->def(f.def).abilities[AltAttack].effects.front().range, .05f);
    scene.decals.push_back({DecalShape::Line, v.pos + dir * .8f, angleOf(dir), {std::max(.1f, reach - .8f), .035f}, glm::vec4(world_->def(f.def).abilities[AltAttack].effects.front().trade ? glm::vec3(.05f, .42f, .62f) : glm::vec3(.70f, .13f, .09f), .7f * v.seen), 1});
  }
}
void Game::telegraphs(FrameScene& scene, const Fighter& f, const FighterView& v) const {
  if (f.castSlot < 0 || f.act == Act::Dead) return;
  const CharacterDef& def = world_->def(f.def);
  const glm::vec3 team = teamColor(f.team);
  const float strength = f.id == me_ ? .5f : 1.f, now = f.castTime - (1 - alpha_) * World::kStep;
  const glm::vec2 dir = f.castDir;
  bool leaps = false, cone = false;
  glm::vec2 lands = v.pos;                       // where a dash straight ahead will have brought it
  const Extent by = world_->extent(f, f.castSlot);
  for (const Effect& usual : world_->castEffects(f)) {
    const Effect e = scaled(usual, by);
    leaps |= e.toAim;
    if (e.kind == EffectKind::MeleeCone && f.castTime < e.at) { if (cone) continue; cone = true; }       // the first of a series says it all
    if (e.at < .1f || f.castTime >= e.at || (f.castSlot == Attack && e.kind == EffectKind::Projectile)) continue;     // too quick for a warning
    const float fill = saturate(now / e.at);
    Decal d;
    d.pos = v.pos; d.angle = angleOf(dir); d.fill = fill;
    d.color = glm::vec4(team, .6f * strength * v.seen);
    switch (e.kind) {
      case EffectKind::MeleeCone: d.shape = DecalShape::Cone; d.size = {e.range, e.halfAngle}; break;
      case EffectKind::Projectile:
        d.shape = DecalShape::Line;
        for (int n = 0; n < e.count; ++n) {
          d.angle = angleOf(dir) + (e.count > 1 ? e.fan * (float(n) / float(e.count - 1) - .5f) : 0.f);
          if (e.apart > 0 && e.count > 1) {             // side by side, as they are fired
            const float off = (float(n) - float(e.count - 1) * .5f) * e.apart;
            const glm::vec2 side = glm::vec2(dir.y, -dir.x) * (off < 0 ? -1.f : 1.f);
            d.pos = v.pos + side * clearDistance(v.pos, side, std::abs(off), e.radius);
          }
          d.size = {clearDistance(d.pos, dirOf(d.angle), e.range, e.radius) + e.radius, e.radius * 2};
          scene.decals.push_back(d);
        }
        continue;
      case EffectKind::Dash:
        if (e.toAim) continue;                          // where it comes down says more
        lands = v.pos + dir * clearDistance(v.pos, dir, e.range, def.width());
        d.shape = DecalShape::Arrow; d.size = {e.range, def.radius * 1.6f}; break;
      case EffectKind::Beam: d.shape = DecalShape::Line; d.size = {world_->ray(v.pos, dir, e.range, e.radius, f.team), .10f}; break;
      case EffectKind::Place: case EffectKind::Summon:
        if (e.range <= 0) continue;
        d.shape = DecalShape::Ring; d.pos = f.castPoint;
        if (e.ring > 0) {                              // each place of the ring
          d.size = {def.things[size_t(e.index)].radius * .8f, .05f};
          for (int n = 0; n < e.count; ++n) d.pos = f.castPoint + dirOf(angleOf(dir) + 2 * kPi * (float(n) + .5f) / float(e.count)) * e.ring, scene.decals.push_back(d);
          continue;
        }
        d.size = {e.kind == EffectKind::Summon ? std::max(.8f, world_->def(std::max(0, e.index)).radius) : e.index >= 0 ? std::max(.4f, def.things[size_t(e.index)].radius) : .5f, .06f};
        break;
      case EffectKind::Lob:
        d.shape = DecalShape::Ring; d.pos = f.castPoint; d.size = {e.blind > 0 ? .7f : e.radius, .05f};
        break;
      case EffectKind::AreaBurst: {
        if (e.range > 0 || leaps) d.pos = f.castPoint; else d.pos = lands;
        Decal edge = d;
        edge.shape = DecalShape::Ring; edge.size = {e.radius, .07f}; edge.fill = 1;
        edge.color = glm::vec4(team, .95f * strength * v.seen);
        scene.decals.push_back(edge);
        d.shape = DecalShape::Disc; d.size = {e.radius, 0};
        break;
      }
      default: continue;
    }
    scene.decals.push_back(d);
  }
}

void Game::preview(FrameScene& scene) const {
  const Fighter& me = world_->fighters()[size_t(me_)];
  if (me.act == Act::Dead || me.castSlot >= 0) return;
  for (int s : {int(Skill), int(Skill2), int(Skill3), int(Ult)}) {
    if (!input_.hold[s]) continue;
    const AbilityDef& a = world_->ability(me, s);
    if (!a.exists() || !a.onRelease || !world_->owns(me, s)) continue;
    const bool ready = world_->ready(me, s) && me.stunned <= 0;
    std::vector<Effect> all = a.effects;           // as large as they are going to be
    for (Effect& e : all) e = scaled(e, world_->extent(me, s));
    // Whoever would be given up for it.
    World::Price price;
    std::vector<int> asked = a.needed;
    if (world_->wait(me, s) > 0) asked.insert(asked.end(), a.sooner.begin(), a.sooner.end());
    if (!asked.empty() && world_->pays(me, asked, a.found > 0 ? s * kCarried + world_->choice(me, s) : int(kNoCard), &price)) {
      const glm::vec4 gold(.62f, .44f, .18f, .9f);
      for (int id : price.creatures) scene.decals.push_back({DecalShape::Ring, views_[size_t(id)].pos, 0, {world_->def(world_->fighters()[size_t(id)].def).radius + .35f, .11f}, gold, 1});
      for (const Thing& t : world_->things()) if (std::find(price.things.begin(), price.things.end(), t.id) != price.things.end()) scene.decals.push_back({DecalShape::Ring, t.pos, 0, {world_->kind(t).radius + .35f, .11f}, gold, 1});
    }
    for (const Effect& e : all) if (e.kind == EffectKind::Summon && e.index >= 0) {
      const glm::vec2 to = aim_ - me.pos, at = me.pos + safeDir(to, dirOf(me.facing)) * std::min(e.range, glm::length(to));
      const glm::vec4 color(ready ? glm::vec3(.30f, .46f, .56f) : glm::vec3(.56f, .16f, .11f), .8f);
      scene.decals.push_back({DecalShape::Ring, e.tribute && !price.creatures.empty() ? views_[size_t(price.creatures.front())].pos : at, 0, {world_->def(e.index).radius + .2f, .06f}, color, 1});
    }
    for (const Effect& e : all) if (e.kind == EffectKind::Beam || (e.kind == EffectKind::Projectile && (e.splash > 0 || e.gather > 0))) {
      const glm::vec2 dir = safeDir(aim_ - me.pos, dirOf(me.facing));
      const glm::vec4 color(ready ? glm::vec3(.30f, .46f, .56f) : glm::vec3(.56f, .16f, .11f), .8f);
      const float far = std::min(clearDistance(me.pos, dir, e.range, e.radius), e.toAim ? glm::length(aim_ - me.pos) : 1e9f);
      scene.decals.push_back({DecalShape::Line, me.pos + dir * .8f, angleOf(dir), {std::max(.1f, far - .8f), e.radius}, color, 1});
      if (e.splash > 0 || e.gather > 0) scene.decals.push_back({DecalShape::Ring, me.pos + dir * far, 0, {std::max(e.splash, e.gather), .05f}, color, 1});
    }
    if (World::Spot at; world_->spot(me, s, aim_, at)) { props_.ghost(scene, content_, at, ready); return; }
    for (const Effect& e : all) if (e.kind == EffectKind::Lob) {
      const glm::vec2 to = aim_ - me.pos;
      const glm::vec2 at = me.pos + safeDir(to, dirOf(me.facing)) * std::min(e.range, glm::length(to));
      scene.decals.push_back({DecalShape::Ring, at, 0, {e.radius, .06f}, glm::vec4(ready ? glm::vec3(.30f, .46f, .56f) : glm::vec3(.56f, .16f, .11f), .8f), 1});
    }
    return;
  }
}

void Game::itemEvent(const Event& e, bool shown) {
  const Fighter& f = world_->fighters()[size_t(e.fighter)];
  const ItemDef& d = world_->shop().items[size_t(e.item)];
  const PowerDef& p = d.power;
  const glm::vec3 over = ground(e.pos, content_.looks[size_t(f.def)].height + 1.1f);
  if (e.fighter == me_) hud_.sprung(world_->placeOf(f, e.item));
  gesture(size_t(e.fighter), d, e.other);
  if (relicEvent(e, shown) || !shown) return;
  if ((p.when == When::Key || p.when == When::Low || p.when == When::Fatal) && size_t(e.item) < content_.items.size() && !(e.fighter == me_ && inEyes())) effects_.token(content_.items[size_t(e.item)], over + glm::vec3(0, .25f, 0));
  if (p.when == When::Fatal) hud_.word(over, d.name.c_str()), camera_.shake(.4f);
  const bool again = d.trick.kind == Trick::Coin && e.amount <= 0;      // or it was only the shield that one of them gives
  if (again) hud_.word(over, "Ready again");
  if (d.twice) {                                                  // the spark that sets it off once more
    effects_.aura(e.pos, {.55f, .78f, .95f});
    return;
  }
  if (d.trick.kind == Trick::Moths) return;                       // they are seen anyway
  const glm::vec3 color = world_->def(f.def).color;
  if ((p.strikes || d.trick.kind == Trick::Double || d.trick.kind == Trick::Hex) && e.other >= 0) {
    const glm::vec2 at = world_->fighters()[size_t(e.other)].pos;
    const FxStyle style = styleFor(p.strike.fx, EffectKind::AreaBurst, color);
    if (p.strike.radius > 0) effects_.burst(at, p.strike.radius, style);
    if (d.trick.kind == Trick::Mirror) effects_.dashStart(at, e.dir, style), effects_.dashStart(e.pos, -e.dir, style);
    if (d.trick.kind == Trick::Double) effects_.aura(at, style.color), hud_.word(ground(at, content_.looks[size_t(world_->fighters()[size_t(e.other)].def)].height + 1.1f), "Worsened");
    if (d.trick.kind == Trick::Hex) effects_.aura(at, kHexed), hud_.word(ground(at, content_.looks[size_t(world_->fighters()[size_t(e.other)].def)].height + 1.1f), "Hexed");
    if (d.trick.kind == Trick::Thread) effects_.aura(at, style.color), effects_.aura(e.pos, style.color);
  }
  for (const Effect& x : p.effects) if (x.kind == EffectKind::Aid) {
    const FxStyle style = styleFor(x.fx, x.kind, color);
    if (style.stuff == FxStyle::Dust) effects_.thud(e.pos, .8f);
    else effects_.aura(e.pos, style.color);
  }
  if (again) effects_.aura(e.pos, {1.f, .78f, .3f});
}

namespace { constexpr const char* kMothFx = "bone_moth"; const glm::vec3 kThreadColor(.62f, .05f, .05f), kLanternColor(1.f, .62f, .24f); }
void Game::carried(float dt) {
  for (size_t i = 0; i < views_.size(); ++i) {
    const Fighter& f = world_->fighters()[i];
    if (f.act == Act::Dead || views_[i].seen < .5f || world_->phase() != Phase::Fighting) continue;
    for (int k = 0; k < kItems; ++k)
      if (const ItemDef* d = world_->item(f, k); d && d->trick.kind == Trick::Ruin)
        if (const float hurt = 1 - f.health / std::max(1.f, world_->most(f)); hurt > .4f) effects_.rage(views_[i].pos, hurt - .3f, dt);
  }
}
void Game::carried(FrameScene& scene) const {
  const auto moth = [&](glm::vec3 pos, float phase, float alpha) {
    if (content_.moth < 0) return;
    Particle p;
    p.pos = pos, p.picture = content_.moth, p.color = {.92f, .84f, .70f, alpha}, p.angle = .5f * std::sin(time_ * 3 + phase);
    p.size = .23f + .05f * std::sin(time_ * 26 + phase);         // wings
    scene.particles.push_back(p);
  };
  for (size_t i = 0; i < views_.size(); ++i) {
    const Fighter& f = world_->fighters()[i];
    const FighterView& v = views_[i];
    if (f.act == Act::Dead || absent(f)) continue;
    const float r = world_->def(f.def).radius;
    for (int k = 0; k < kItems; ++k) {
      const ItemDef* d = world_->item(f, k);
      if (!d) continue;
      const float tally = f.itemTally[k], left = f.itemTime[k];
      switch (d->trick.kind) {
        case Trick::Root:
          if (v.seen <= 0 || tally <= 0) break;
          scene.decals.push_back({DecalShape::Ring, v.pos, 0, {r * 1.5f + .30f, .10f}, glm::vec4(.30f, .42f, .18f, .85f * v.seen), tally / d->trick.time});
          if (tally >= d->trick.time) for (int n = 0; n < 7; ++n) {
            const float a = float(n) * 2 * kPi / 7 + float(f.id);
            scene.decals.push_back({DecalShape::Line, v.pos + dirOf(a) * (r * 1.5f + .3f), a, {.45f + .18f * std::sin(float(n) * 2.4f), .07f}, glm::vec4(.24f, .20f, .11f, .9f * v.seen), 1});
          }
          break;
        case Trick::Lantern: {
          const glm::vec2 at = f.itemSpot[k];
          if (left <= 0 || (int(i) != me_ && !inView(at))) break;
          const float near = saturate(left / .4f);
          scene.decals.push_back({DecalShape::Disc, at, 0, {.95f, 0}, glm::vec4(.05f, .03f, .015f, .55f), 1});       // so that it shows in the sun too
          scene.decals.push_back({DecalShape::Ring, at, 0, {.95f, .10f}, glm::vec4(kLanternColor, 1), left / d->trick.time});
          scene.lights.push_back({ground(at, .7f), 3.4f, kLanternColor * 4.5f * near});
          Particle flame;
          flame.pos = ground(at, .05f), flame.size = .30f * near, flame.picture = kFlame, flame.color = glm::vec4(glm::vec3(1), 1), flame.angle = float(f.id) * 2.1f;
          scene.particles.push_back(flame);
          break;
        }
        case Trick::Egg:
          if (left > 0 && v.seen > 0) scene.decals.push_back({DecalShape::Ring, v.pos, 0, {r * 1.5f + .30f, .10f}, glm::vec4(.86f, .66f, .26f, .9f * v.seen), 1 - left / d->trick.time});
          break;
        case Trick::Thread: {
          if (left <= 0 || f.itemMate[k] <= 0) break;
          const FighterView& o = views_[size_t(f.itemMate[k] - 1)];
          if (o.seen <= 0 && int(i) == me_) break;
          const glm::vec2 way = o.pos - v.pos;
          const float far = glm::length(way), tight = saturate(far / d->trick.most), fade = saturate(left / .3f);
          Trail t;
          t.color = glm::vec4(kThreadColor * 1.1f, fade);
          for (int n = 0; n <= 14; ++n) {                      // it sags, less the farther they pull it
            const float s = float(n) / 14;
            t.points.push_back(glm::vec4(ground(v.pos + way * s, 1.05f - (1 - tight) * 2.2f * s * (1 - s) + .02f * std::sin(time_ * 9 + s * 12)), .022f + .012f * tight));
          }
          scene.trails.push_back(std::move(t));
          if (far > .01f) scene.decals.push_back({DecalShape::Line, v.pos, angleOf(way / far), {far, .05f}, glm::vec4(kThreadColor * .5f, .5f * fade), 1});
          break;
        }
        case Trick::Moths:
          if (v.seen > 0) for (int n = 0; n < int(tally); ++n) {
            const float a = time_ * 1.9f + float(n) * 2 * kPi / d->trick.most;
            moth(ground(v.pos + dirOf(a) * (.72f + .1f * std::sin(time_ * 2.3f + float(n))), 1.35f + .18f * std::sin(time_ * 3.1f + float(n) * 1.7f)), float(n) * 2.f, v.seen);
          }
          break;
        case Trick::Coat:
          if (v.seen > 0) scene.decals.push_back({DecalShape::Ring, v.pos, 0, {r * 1.5f + .24f, .05f}, tally > 0 ? glm::vec4(.66f, .32f, .22f, .7f * v.seen) : glm::vec4(.36f, .39f, .44f, .8f * v.seen), 1});
          break;
        default: break;
      }
    }
  }
  for (const Projectile& p : world_->projectiles()) if (p.effect.fx == kMothFx && (p.owner == me_ || inView(p.pos))) moth(ground(shotPos(p), 1.25f), float(p.id), 1);
}

// A fighter from close by. side: which way the camera stands to look past them, and which side of the picture they are on.
Camera Game::closeUp(const FighterView& v, float side, float along) const {
  float best = 0, room = -1;
  for (const float a : {.55f, .85f, .25f, 1.2f, -.55f, -.9f, 1.6f, -1.3f}) {      // where nothing stands in between
    const float clear = clearDistance(v.pos, dirOf(v.facing + a * side), 4.2f, .35f);
    if (clear > room + .3f) room = clear, best = a;
  }
  const float turn = v.facing + (best - .16f * along * (best < 0 ? -1.f : 1.f)) * side, far = std::max(1.9f, std::min(room, 4.0f)) - .35f * along;
  const bool flat = v.def >= 0 && content_.defs[size_t(v.def)].flat;             // wings, and a loop at the end
  const glm::vec3 body = ground(v.pos, flat ? 1.5f : 1.18f), eye = body + glm::vec3(std::sin(turn) * far, .12f + .10f * along, std::cos(turn) * far);
  const glm::vec3 look = glm::normalize(body - eye), right = glm::normalize(glm::cross(look, glm::vec3(0, 1, 0)));
  Camera c;
  c.fovY = std::min(1.05f, 2 * std::atan((flat ? 1.75f : 1.28f) / far)), c.nearZ = .15f, c.farZ = 120;      // as much of a fighter in a corner as anywhere else
  c.eye = eye + right * (.52f * side), c.target = body + right * (.52f * side);
  return c;
}
Camera Game::openingCamera() const {
  const float t = 1 + world_->phaseTime() / World::kOpening;
  if (t < .5f && crowd()) {                      // the whole place, turning slowly
    const glm::vec2 half = content_.arena.half;
    Camera c;
    c.fovY = .62f;
    const float far = std::max(half.x / 1.6f, half.y) * 1.18f / std::tan(c.fovY / 2), turn = .16f - .24f * t, high = .92f - .10f * t;
    c.target = {0, 0, half.y * .10f};
    c.eye = c.target + glm::vec3(std::sin(turn) * std::cos(high), std::sin(high), std::cos(turn) * std::cos(high)) * far;
    c.nearZ = 1, c.farZ = far * 3;
    return c;
  }
  if (t < .5f) return closeUp(views_[size_t(std::max(0, nearestFoe(me_)))], 1, t / .5f);
  const bool eyes = world_->def(me().def).eyes.exists();        // it ends in there
  const Camera own = closeUp(views_[size_t(me_)], -1, std::min(1.f, (t - .5f) / .36f)), over = eyes ? eyes_.camera() : camera_.camera();
  const float k = smooth((t - .84f) / .16f);
  Camera c = own;
  c.eye = glm::mix(own.eye, over.eye, k), c.target = glm::mix(own.target, over.target, k), c.fovY = glm::mix(own.fovY, over.fovY, k), c.nearZ = glm::mix(own.nearZ, over.nearZ, k);
  return c;
}

// The light that shows this player anything at all, if the character is one for the dark. The areas that cameras light up are for the whole team to
// see, and their light is there for everybody.
float Game::shining(const Thing& t) const {
  const float since = world_->switched(t) + alpha_ * World::kStep;
  return world_->vivid(t) ? saturate(since * 6) : saturate(1 - since * 3);
}
void Game::lamps(FrameScene& scene) const {
  const Fighter& me = world_->fighters()[size_t(me_)];
  const FighterView& v = views_[size_t(me_)];
  if (const BeamDef& b = world_->def(me.def).beam; b.dark) {
    scene.vision.dark = dark_ * fog_, scene.vision.near = b.near;
    scene.vision.lamps.push_back({v.pos, v.facing, b.length, b.halfAngle, hand_, .25f, false});
  }
  if (world_->swarms(me)) for (const Fighter& f : world_->fighters())           // each of them sees for its player
    if (f.fly && f.owner == me_ && f.act != Act::Dead) scene.vision.lamps.push_back({views_[size_t(f.id)].pos, 0, world_->def(me.self).swarm.sight, kPi, 1, 0, true});
  for (const Thing& t : world_->things()) {
    const ThingDef::Glare& g = world_->kind(t).glare;
    const float shine = g.exists() && !t.gone ? shining(t) : 0.f, k = shine * (.94f + .06f * std::sin(time_ * 21 + float(t.id)));
    if (shine <= 0 || blind() || (t.team != me.team && !inView(t.pos))) continue;
    const float flare = 1 + (world_->vivid(t) ? 2.5f * std::exp(-9 * world_->switched(t)) : 0.f);      // the moment it goes on
    scene.vision.lamps.push_back({t.pos, t.angle, g.length, g.halfAngle, k, .85f, t.team == me.team});
    const glm::vec2 dir = dirOf(t.angle);
    scene.lights.push_back({ground(t.pos + dir * .35f, .7f), 1.9f, glm::vec3(1.5f, 1.12f, .62f) * k * flare});
    scene.particles.push_back({ground(t.pos + dir * .16f, .42f), .26f * std::sqrt(flare), glm::vec4(2.6f, 1.9f, .95f, .7f * k)});
  }
}

const std::vector<FrameScene>& Game::views(FrameScene& scene, glm::vec2 screen) {
  const size_t most = content_.renderer->quality() == Quality::Low ? 2 : size_t(Renderer::kViews);
  struct Door { Energy* energy; const Thing* mate; float far; };        // no mate: a window into another time
  std::vector<Door> doors;
  if (!blind() && !through_) for (Energy& e : scene.energies) {
    const bool window = e.kind == Energy::Window && e.id == kWindow && other_.on();
    if (!window && (e.kind != Energy::Doorway || e.id < 0 || e.special <= 0)) continue;
    const Thing* mate = nullptr;
    if (!window) for (const Thing& t : world_->things()) if (t.id == e.id) mate = world_->mate(t);
    glm::vec2 at;
    if ((!mate && !window) || !projected(scene.camera, e.pos + glm::vec3(0, 1, 0), screen, at)) continue;
    at /= screen;
    if (at.x < -.12f || at.x > 1.12f || at.y < -.2f || at.y > 1.2f) continue;      // nobody sees it
    doors.push_back({&e, mate, glm::distance(e.pos, scene.camera.target)});
  }
  std::sort(doors.begin(), doors.end(), [](const Door& a, const Door& b) { return a.far < b.far; });
  if (doors.size() > most) doors.resize(most);
  beyond_.resize(doors.size());
  for (size_t i = 0; i < doors.size(); ++i) {
    Energy& e = *doors[i].energy;
    beyond_[i] = {};
    if (!doors[i].mate) {                         // the same place, so the view goes straight through
      e.view = int(i), e.wide = 1.35f, e.beyond = glm::vec3(0);
      beyond_[i].camera = Renderer::lookThrough(scene.camera, e);
      through(beyond_[i], e);
      continue;
    }
    e.view = int(i), e.wide = 1.55f, e.beyond = ground(doors[i].mate->pos) + glm::vec3(0, .03f, 0) - e.pos;
    beyond_[i].camera = Renderer::lookThrough(scene.camera, e);
    compose(beyond_[i], {1, 1}, false, nullptr, doors[i].mate);
  }
  return beyond_;
}
void Game::build(FrameScene& scene, glm::vec2 screen, bool showHud) const { compose(scene, screen, showHud, through_ && !opening() && victor() < 0 ? watched() : nullptr); }
void Game::compose(FrameScene& scene, glm::vec2 screen, bool showHud, const Thing* lens, const Thing* door) const {
  const FightKeys keys(world_->def(me().def).eyes.exists());
  scene.time = time_;
  const int winner = victor();
  const bool posed = winner >= 0 || opening(), page = onPage() && !lens && !door;
  if (!door) scene.camera = opening() ? openingCamera() : winner >= 0 ? closeUp(views_[size_t(winner)], winner == me_ ? -1.f : 1.f, saturate((world_->phaseTime() - Hud::kEnding) / 4)) : camera_.camera();
  scene.scenery = true, scene.sceneryThins = !lens && (door || posed || out_ > 0);       // nothing stands between somebody's eyes and that somebody
  if (!page) scene.decals = content_.scenery2d;
  if (!page) wreckage_.emit(scene);
  wreckage_.boxes(scene);
  const auto& fighters = world_->fighters();
  const float playerHealth = fighters[me_].health / std::max(1.f, world_->most(fighters[me_]));
  const float low = !posed && playerHealth > 0 && playerHealth < .28f ? .14f + .06f * std::sin(time_ * 5) : 0.f;
  scene.env = placeLight(content_.arena, content_.covered);
  if (const float far = glm::distance(scene.camera.eye, scene.camera.target); far > 40) scene.env.fogDensity *= 40 / far;      // or a look at the whole arena would show nothing but air
  if (sand_ > 0 && !lens) {                       // the air is full of sand
    scene.env.fogColor = glm::mix(scene.env.fogColor, glm::vec3(.50f, .335f, .17f) * (.35f + .65f * saturate(glm::length(scene.env.sunColor) / 3)), .9f * sand_);
    scene.env.fogDensity *= 1 + 2.2f * sand_, scene.env.sunColor *= glm::mix(glm::vec3(1), glm::vec3(.82f, .62f, .40f), sand_), scene.env.vignette += .12f * sand_;
  }
  scene.vision = {}, scene.vision.eye = door ? door->pos : views_[size_t(me_)].pos, scene.vision.strength = fog_;
  scene.lens = {};
  if (lens) {
    // Its own lamp is one that nobody notices: the picture gets dark a few steps ahead, where that ends.
    const ThingDef::Glare& g = world_->kind(*lens).glare;
    const float vivid = shining(*lens);
    scene.camera = lensOf(*lens);
    scene.env.sunColor = {0, 0, 0}, scene.env.iblIntensity *= 1.5f, scene.env.vignette = 0;
    scene.lens = {1, vivid, torn_};
    scene.vision = {lens->pos, 0, 1, .6f, {{lens->pos, lens->angle, g.length * 1.35f, 1.1f, 1, 0, false}}};
    scene.lights.push_back({scene.camera.eye, g.length * 1.2f, glm::mix(glm::vec3(2.2f), glm::vec3(5.2f, 4.1f, 2.5f), vivid)});
    scene.lights.push_back({ground(lens->pos + dirOf(lens->angle) * (g.length * .5f), 1.6f), g.length * .7f, glm::mix(glm::vec3(.8f), glm::vec3(2.4f, 1.8f, 1.1f), vivid)});
  } else lamps(scene);
  const bool eyes = out_ <= 0 && !posed;
  const auto close = [&](glm::vec3 body) { return !eyes && opening() && world_->def(me().def).eyes.exists() && glm::distance(scene.camera.eye, body) < .75f; };      // the camera is about to go in
  for (const Wall& w : wreckage_.walls()) scene.occluders.push_back({w.center, w.half * w.core, w.angle, w.height, w.circle, w.tall()});
  for (const Wall& w : world_->built()) if (w.height >= 1) scene.occluders.push_back({w.center, w.half * w.core, w.angle, w.height, w.circle, w.tall() && !w.low});
  for (const Thing& t : world_->things()) if (const ThingDef& k = world_->kind(t); k.veil > 0 && !t.gone && t.age >= k.arm)       // the side that drew a curtain sees through it
    scene.occluders.push_back({t.pos, {k.veil * t.extent.size, .06f}, t.angle, 3, false, !lens && !door && t.team != fighters[size_t(me_)].team});
  if (!posed) middle(scene);
  scene.env.slow = posed || lens || door ? 0.f : slow_;
  scene.env.past = posed || lens || door ? 0.f : pastness_;
  if (past_ || pastness_ > 0) scene.env.present = ground(views_[size_t(me_)].pos, .85f);
  if (night_ > 0 && !posed && !lens) scene.env.sunColor *= glm::mix(glm::vec3(1), glm::vec3(.46f, .30f, .30f), night_), scene.env.iblIntensity *= 1 - .38f * night_, scene.env.vignette += .30f * night_;
  const float dreads = posed || lens || me().act == Act::Dead ? 0.f : saturate((views_[size_t(me_)].dread - 5) / 5), heart = std::pow(.5f + .5f * std::sin(time_ * 7.8f), 4.f);
  if (dreads > 0) scene.env.vignette += .30f * dreads;
  scene.env.hurt = posed ? 0.f : (calm_ ? .45f : 1.f) * std::max({hurt_ * .3f, low, dreads * (.06f + .12f * heart), bitten_ * (.19f + .06f * std::sin(time_ * 7))});
  for (size_t i = 0; i < fighters.size(); ++i) {
    const Fighter& f = fighters[i];
    if (!posed && !lens && !door && world_->swarms(f)) swarm(scene, i);
    if (f.act == Act::Dead && !posed && views_[i].dread > .01f) dread(scene, i, world_->def(f.def).radius);      // they look on, and close one after the other
    if (soars(f)) scene.instances.push_back(soaring(i)), wing(scene, i);      // everybody sees that, and where it comes down
    if (absent(f)) continue;
    FighterView shown;
    if (door && f.act != Act::Dead) shown = views_[i], shown.seen = f.cover && f.castSlot < 0 && f.team != fighters[size_t(me_)].team ? 0.f : world_->clearSight(door->pos, f.pos) ? 1.f : shown.seen;
    if (lens && f.act != Act::Dead) shown = views_[i], shown.seen = f.cover && f.castSlot < 0 && f.team != fighters[size_t(me_)].team ? 0.f : 1.f;     // a camera sees for itself
    const FighterView& v = (lens || door) && f.act != Act::Dead ? shown : views_[i];
    const glm::vec3 team = colorOf(f);
    Instance body = fighterInstance(i);
    body.rim = glm::vec3(.05f) + team * .12f;
    body.flash = glm::vec3(1.f, .93f, .85f) * (v.flash * v.flash * (calm_ ? .07f : .22f));
    if (f.slowed > 0 || world_->drag(f) < 1) body.tint = {.62f, .82f, 1.1f, 1};
    if (v.shell > 0) body.rim += glm::vec3(.12f, .34f, .62f) * (v.shell * (.75f + .25f * std::sin(time_ * 3.1f + float(i))));
    if (f.invulnerable > 0) body.rim = glm::vec3(.22f) + team * .2f;
    if (world_->swarms(f) || f.fly) {              // about to burst, or on the hunt
      if (f.castSlot == Skill && !world_->castEffects(f).empty()) { const float full = saturate(f.castTime / std::max(.05f, world_->castEffects(f).front().at)); body.rim += glm::mix(glm::vec3(.4f, 1.f, .1f), glm::vec3(1.f, .5f, .1f), full) * (1.6f * full * full), body.flash += glm::vec3(.9f, .8f, .3f) * (.25f * full * full); }
      if (int(i) == me_) body.rim += world_->def(f.def).color * .55f + glm::vec3(.10f);       // the one that is flown
      if (v.taken > 0) body.rim += world_->def(f.def).color * (2.2f * v.taken * v.taken), body.flash += glm::vec3(.5f, .6f, .3f) * (.35f * v.taken * v.taken);
      if (world_->raving(f)) body.rim += glm::vec3(1.f, .16f, .03f) * (.55f + .15f * std::sin(time_ * 19 + float(f.id)));
    }
    const CharacterLook& look = content_.looks[size_t(f.def)];
    const float fall = kit(i) ? std::clamp(kit(i)->death.length, .6f, 1.6f) : look.clips.death >= 0 ? std::clamp(look.info[size_t(look.clips.death)].duration, .6f, 1.2f) : .15f;
    if (f.act == Act::Dead) body.dissolve = saturate((v.dead - fall - (training() ? 0.f : kLies)) / kDissolve);
    else body.dissolve = 1 - v.appear;
    body.fromAbove = world_->coils(f);
    if (world_->coils(f)) coil(scene, i, body);     // what of it can be seen, even if its head can't
    if (world_->heaves(f) && !soars(f)) bell(scene, i, body);      // it may be in sight when its owner isn't
    if (v.seen < 1) { body.tint.a = v.seen; body.castShadow = false; }
    if (v.seen <= 0 || Rifts::gone(f)) continue;
    if (f.cover && f.team == fighters[size_t(me_)].team) body.tint.a *= .8f;       // out of sight, as long as it keeps still
    if (f.bay == Bay::Planning) body.throughWalls = true, body.castShadow = false, body.rim = glm::vec3(.95f, .92f, .80f);      // the player is out of the world, and this is only what is to come
    if (f.vanished > 0 || world_->walks(f)) body.tint.a *= .45f, body.castShadow = false;
    if (world_->ghostly(f)) body.tint = glm::vec4(glm::vec3(.62f, .72f, .74f), body.tint.a * .55f), body.rim = glm::vec3(.30f, .40f, .42f), body.castShadow = false;
    if (const Kit* k = kit(i); k && k->face >= 0 && !posed && world_->unmasked(f)) body.hidden.push_back(k->face);
    const size_t fresh = scene.instances.size();
    if (body.dissolve < 1 && !soars(f)) {
      const size_t first = scene.instances.size();
      body.shadowOnly = int(i) == me_ && (eyes || out_ < .12f || close(ground(v.pos, world_->def(f.def).eyes.height)));
      scene.instances.push_back(body);
      v.actor.holding(scene.instances, int(first), f.hand);
      for (size_t n = first + 1; n < scene.instances.size(); ++n) { Instance& held = scene.instances[n]; held.shadowOnly = body.shadowOnly; if (body.throughWalls) held.throughWalls = true, held.castShadow = false, held.rim = body.rim; }
    }
    if (f.act == Act::Dead) continue;
    if (posed) continue;
    if (!lens && !door && fresh < scene.instances.size()) stagger(scene, i, fresh), feign(scene, i, fresh);
    if (world_->def(f.def).hangar.exists() && !soars(f)) wing(scene, i);
    if (const Kit* k = kit(i); k && k->choir >= 0) choir_.emit(scene, k->choir, int(i));
    if (showsMusic(f)) int(i) == me_ && !lens ? song_.ground(scene, *world_, f, v.pos, ahead()) : SongView::beat(scene, *world_, f, v.pos, ahead(), team, v.seen);
    const float r = world_->def(f.def).radius;
    scene.occluders.push_back({v.pos, glm::vec2(r * .75f), 0, 1.7f, true, false});   // soft shadows from fires and spells
    const bool creature = f.brain == Brain::Creature;
    if (f.lit > 0) scene.decals.push_back({DecalShape::Ring, v.pos, 0, {r * 1.5f + .2f, .06f}, glm::vec4(.95f, .72f, .36f, .9f * v.seen), float(f.lit) / float(world_->lasting(Lit).most)});
    for (const Status& s : f.lasting) {                // open cuts, tallied around the feet
      if (s.by < 0 || !world_->def(fighters[size_t(s.by)].def).sheath.exists()) continue;
      const auto& moves = world_->def(fighters[size_t(s.by)].def).abilities;
      if (std::none_of(std::begin(moves), std::end(moves), [&](const AbilityDef& a) { return std::any_of(a.effects.begin(), a.effects.end(), [&](const Effect& e) { return e.kind == EffectKind::Reap && e.index == s.kind; }); })) continue;     // what their items leave behind is no cut
      const int most = world_->lasting(s.kind).most;
      const bool full = s.stacks >= most;
      const float beat = full ? .8f + .2f * std::sin(time_ * 14) : .85f;
      for (int n = 0; n < s.stacks; ++n) {
        const float a = 2 * kPi * float(n) / float(most) + kPi / float(most);
        scene.decals.push_back({DecalShape::Line, v.pos + dirOf(a) * (r * 1.5f + .10f), a + .35f, {.38f, full ? .13f : .10f}, glm::vec4(full ? glm::vec3(.72f, .20f, .12f) : glm::vec3(.40f, .09f, .06f), beat * v.seen), 1});
      }
    }
    if (v.dread > .01f) dread(scene, i, r);
    if (f.answer > 0) {                                // still water: the ring runs out, and circles draw together in it
      scene.decals.push_back({DecalShape::Ring, v.pos, 0, {r * 1.5f + .26f, .05f}, glm::vec4(.86f, .90f, .94f, .95f * v.seen), saturate(f.answer / .7f)});
      scene.decals.push_back({DecalShape::Disc, v.pos, 0, {r * 1.5f + .26f, 0}, glm::vec4(.42f, .56f, .62f, .30f * v.seen), 1});
      for (int n = 0; n < 2; ++n) {
        const float k = glm::fract(time_ * 2.2f + float(n) * .5f);
        scene.decals.push_back({DecalShape::Ring, v.pos, 0, {glm::mix(r * 1.5f + 1.1f, r * 1.1f, k), .02f + .02f * k}, glm::vec4(.80f, .88f, .92f, .8f * std::sin(k * kPi) * v.seen), 1});
      }
    }
    if (f.shield > 0) scene.decals.push_back({DecalShape::Ring, v.pos, 0, {r * 1.5f + .09f, .05f}, glm::vec4(.55f, .66f, .74f, .85f * v.seen), 1});
    if (const BeamDef& b = world_->def(f.def).beam; b.length > 0 && kit(i) && kit(i)->beam != glm::vec3(0) && (b.dark || !v.actor.emptyHanded()) && f.stunned <= 0) {
      // A hand light: a soft beam on the ground and a few soft lights along it.
      const glm::vec3 beam = kit(i)->beam;
      const float angle = b.dark ? v.facing : v.actor.looking(), far = clearDistance(v.pos, dirOf(angle), b.length, .1f);
      scene.decals.push_back({DecalShape::Beam, v.pos, angle, {far, b.halfAngle}, glm::vec4(beam, .22f * v.seen), 1});
      for (float at : {.3f, .6f, .9f}) scene.lights.push_back({ground(v.pos + dirOf(angle) * far * at, 1.1f), 1.2f + far * at * .42f, beam * v.seen});
    }
    if (int(i) == me_ && eyes) { telegraphs(scene, f, v); continue; }
    scene.decals.push_back({DecalShape::Disc, v.pos, 0, {r * 1.45f, 0}, glm::vec4(team * .6f, .26f * v.seen), 1});
    if (world_->def(f.def).wings && !world_->def(f.def).flat) scene.decals.push_back({DecalShape::Disc, v.pos, 0, {.30f, 0}, glm::vec4(0, 0, 0, .62f * v.seen), 1});      // straight below it, so that everybody knows where it is
    if (f.fly && f.owner >= 0) {                       // thinner than the one that is flown; the one its player would change to has corners
      scene.decals.push_back({DecalShape::Ring, v.pos, 0, {r * 1.35f, .04f}, glm::vec4(team, (f.owner == me_ ? .30f : .55f) * v.seen), 1});
      if (f.owner == me_ && !lens && !door) watches(scene, i);
      if (nextFly_ == f.id) for (int n = 0; n < 4; ++n) scene.decals.push_back({DecalShape::Line, v.pos + dirOf(float(n) * kPi / 2 + kPi / 4) * (r * 1.35f + .10f), float(n) * kPi / 2 + kPi / 4, {.20f, .09f}, glm::vec4(world_->def(world_->fighters()[size_t(f.owner)].self).color, .95f), 1});
      continue;
    }
    scene.decals.push_back({DecalShape::Ring, v.pos, 0, {r * 1.5f, .075f}, glm::vec4(team, .9f * v.seen), 1});
    if (creature && f.entering > 0) continue;
    if (int(i) == me_ && !lens && !door) {
      const glm::vec2 to = aim_ - v.pos, dir = safeDir(to, dirOf(v.facing));
      const float reach = std::min(glm::length(to), 3.2f);
      scene.decals.push_back({DecalShape::Cone, v.pos + dir * (r * 1.5f + .52f), angleOf(-dir), {.4f, .62f}, glm::vec4(team, .85f), 1});
      if (reach > 1.5f) scene.decals.push_back({DecalShape::Line, v.pos + dir * 1.2f, angleOf(dir), {reach - 1.2f, .05f}, glm::vec4(team, .3f), 1});
      scene.decals.push_back({DecalShape::Ring, aim_, 0, {.2f, .035f}, glm::vec4(.75f, .76f, .76f, .55f), 1});
      if (const AbilityDef& leap = world_->def(f.def).abilities[Dash]; f.air > 0 && leap.hop.window > 0) {
        // A circle closes on the feet: press again when it turns green.
        const float left = std::max(0.f, f.air + (1 - alpha_) * World::kStep), t = left / leap.effects.front().duration;
        const glm::vec3 c = f.hopMissed ? glm::vec3(.55f, .16f, .1f) : left <= leap.hop.window ? glm::vec3(.32f, .75f, .34f) : glm::vec3(.62f, .64f, .66f);
        scene.decals.push_back({DecalShape::Ring, v.pos, 0, {r * 1.5f + 1.5f * t, .06f}, glm::vec4(c, f.hopMissed ? .5f : .9f), 1});
      }
    }
    if (int(i) == me_ && f.foothold > 0)          // the card a jump would lead to
      for (const Thing& t : world_->things()) if (t.id == f.foothold) scene.decals.push_back({DecalShape::Ring, t.pos, 0, {1.15f, .08f}, glm::vec4(.72f, .54f, .24f, .85f), 1});
    if (world_->heaves(f)) gauge(scene, i);
    if (f.charging > 0 && f.chargeSlot >= 0) {      // how far the charge is
      const AbilityDef::Charge& c = world_->ability(f, f.chargeSlot).charge;
      const float full = saturate((f.charging + (alpha_ - 1) * World::kStep) / std::max(.01f, c.full));
      const glm::vec3 light = glm::mix(team, world_->def(f.def).color, .5f) * (full >= 1 ? 1.5f + .3f * std::sin(time_ * 18) : .9f);
      scene.decals.push_back({DecalShape::Ring, v.pos, 0, {r * 1.5f + .22f, .10f}, glm::vec4(light, .95f * v.seen), full});
    }
    telegraphs(scene, f, v);
  }
  // Where the rays of a thing will go, before they do.
  for (const Thing& t : world_->things()) {
    const ThingDef& d = world_->kind(t);
    if (t.gone || (t.team != fighters[size_t(me_)].team && !inView(t.pos))) continue;
    const float age = t.age + (alpha_ - 1) * World::kStep, since = t.uses > 0 ? t.since + (alpha_ - 1) * World::kStep : age - d.arm - d.fuse;
    for (size_t n = 0; n < d.effects.size(); ++n) {
      const Effect e = scaled(d.effects[n], t.extent);
      if (e.kind != EffectKind::Rays || since >= e.at) continue;
      const float wait = n == 0 ? d.arm + d.fuse : e.at - d.effects[n - 1].at, warn = saturate(1 - (e.at - since) / std::max(.05f, wait));
      for (int l = 0; l < e.lines; ++l) {
        const float angle = t.angle + e.angle + 2 * kPi * float(l) / float(e.lines);
        scene.decals.push_back({DecalShape::Line, t.pos, angle, {clearDistance(t.pos, dirOf(angle), e.range, .05f), e.radius * (.5f + warn)}, glm::vec4(teamColor(t.team), .25f + .55f * warn), 1});
      }
      break;
    }
  }
  props_.emit(scene, *world_, me_, fog_ < .5f || lens || door, teamColor(fighters[size_t(me_)].team), teamColor(-1));
  std::vector<Rifts::Body> flying = riders();
  if (lens) for (Rifts::Body& b : flying) b.seen = 1;
  rifts_.emit(scene, *world_, flying, lens || door ? -1 : me_, lens || door || padded_ || steers_ ? nullptr : &aim_);
  if (!posed) carried(scene), relics(scene);
  if (!posed && !lens) orbs(scene);
  if (!lens && !door) preview(scene);
  if (door) std::erase_if(scene.energies, [&](const Energy& e) { return e.id == door->id; });      // one doesn't see the frame one looks out of
  for (const Remains& r : remains_) if (r.team == fighters[size_t(me_)].team || inView(r.pos)) scene.instances.push_back(r.instance);
  if (!lens && !door && !posed) posts(scene), clockwork(scene), playhouse(scene);
  squares(scene);
  throws(scene);
  echoes(scene);
  if (!lens && !door) hearing(scene);
  for (const Ghost& g : ghosts_) {
    if (g.age < .045f) continue;          // still inside its owner
    Instance i = g.instance;
    if (g.life > 0) i.rim *= 1 - g.age / g.life; else i.tint.a = .34f * (1 - g.age / kGhostLife);
    scene.instances.push_back(i);
  }
  effects_.emit(scene);
  if (!lens && !door && !posed) midges_.emit(scene, content_.art.midge);
  if (!lens && !door && !page) life_.emit(scene, content_);
  if (world_->def(me().def).eyes.exists() && out_ < .7f && !posed) emitEyes(scene);
  if (lens) for (Instance& i : scene.instances) i.seeThrough = false;
  if (page) flat::lay(scene);
  if (!posed) scene.maw = maw::edge(*world_);
  if (!posed && !page) maw::teeth(scene, content_.fang, glm::vec2(scene.camera.target.x, scene.camera.target.z));
  if (page && docked(fighters[size_t(me_)])) {      // from out there it shows only what always stands there
    scene.vision.strength = 0;
    if (fighters[size_t(me_)].bay == Bay::Placing) {
      const glm::vec2 to = fighters[size_t(me_)].landing;
      const float beat = std::fmod(time_ * 1.4f, 1.f);
      const glm::vec3 c = colorOf(fighters[size_t(me_)]) * 1.6f;
      const glm::vec2 from = fighters[size_t(me_)].pos;
      const float reach = world_->def(fighters[size_t(me_)].self).hangar.reach;        // no farther than this from where it left
      scene.decals.push_back({DecalShape::Disc, from, 0, {reach, 0}, glm::vec4(c, .16f), 1});
      scene.decals.push_back({DecalShape::Ring, from, 0, {reach, .10f}, glm::vec4(c, 1), 1});
      scene.decals.push_back({DecalShape::Ring, from, 0, {.30f, .06f}, glm::vec4(c, .6f), 1});
      scene.decals.push_back({DecalShape::Disc, to, 0, {.8f, 0}, glm::vec4(c, .55f), 1});
      scene.decals.push_back({DecalShape::Ring, to, 0, {.8f, .12f}, glm::vec4(c, 1), 1});
      scene.decals.push_back({DecalShape::Ring, to, 0, {.8f + 1.4f * beat, .09f}, glm::vec4(c, 1 - beat), 1});
      for (int k = 0; k < 4; ++k) { const float a = float(k) * kPi / 2; scene.decals.push_back({DecalShape::Line, to + dirOf(a) * 1.15f, a, {.8f, .10f}, glm::vec4(c, .95f), 1}); }
    }
  }
  const auto onScreen = [&](glm::vec3 at, glm::vec2& out) { return projected(scene.camera, page ? flat::laid(at) : at, screen, out); };
  if (const Fighter& me = fighters[me_]; me.blinded > 0 && me.act != Act::Dead) {
    UiRect glare; glare.pos = {0, 0}; glare.size = screen; glare.color = calm_ ? glm::vec4(.17f, .18f, .20f, .97f * saturate(me.blinded / .95f)) : glm::vec4(.93f, .94f, .95f, saturate(me.blinded / .95f));
    scene.rects.push_back(glare);
  }
  if (!showHud) return;
  if (shopping()) { page_.draw(scene, screen, content_, roster_, *world_, me_, builds_, mode_.names); return; }
  if (eyes) {
    std::vector<glm::vec2> behind;
    for (size_t i = 0; i < fighters.size(); ++i)
      if (const Fighter& f = fighters[i]; f.team != me().team && !f.wild() && f.act != Act::Dead && !absent(f) && views_[i].seen > .5f && aside(views_[i].pos)) behind.push_back(safeDir(views_[i].pos - views_[size_t(me_)].pos, {0, 1}));
    eyes_.draw(scene, screen, *world_, me(), behind);
  }
  if (glm::vec2 at; !lens && !posed && scene.vision.dark > .05f && fighters[size_t(me_)].act != Act::Dead && onScreen(ground(aim_, .02f), at)) {      // the ring on the ground is lost in the dark
    const float r = screen.y * .0085f;
    UiRect ring; ring.pos = at - r, ring.size = glm::vec2(2 * r), ring.radius = r, ring.border = std::max(1.5f, r * .2f), ring.color = {.92f, .86f, .72f, .62f * scene.vision.dark};
    scene.rects.push_back(ring);
  }
  if (const Fighter& own = me(); showsMusic(own) && !eyes && !lens) {      // below the bars of the others
    std::vector<glm::vec2> foes;
    for (size_t i = 0; i < fighters.size(); ++i) if (const Fighter& f = fighters[i]; f.team != own.team && !f.wild() && f.act != Act::Dead && views_[i].seen > .5f) if (glm::vec2 at; onScreen(ground(views_[i].pos, .8f), at) && at.x > 0 && at.y > 0 && at.x < screen.x && at.y < screen.y) foes.push_back(views_[i].pos);
    if (Ui ui(scene, screen, uiScale(screen)); true) song_.over(ui, *world_, own, views_[size_t(me_)].pos, ahead(), foes, [&](glm::vec2 at, glm::vec2& out) { return projected(scene.camera, ground(at), screen, out); });
    scene.layer();
  }
  std::vector<glm::vec3> placed;                          // z: how far it reaches up
  for (size_t i = 0; i < fighters.size() && !posed; ++i) {
    const Fighter& f = fighters[i];
    glm::vec2 at;
    if (f.wild() && f.health >= world_->most(f) && f.lasting.empty()) continue;             // as long as nobody bothers them they are part of the place
    if (camera_.wide() > .3f && world_->swarms(me()) && f.team == me().team) continue;      // they have pins there
    if (f.fly && f.lasting.empty() && views_[i].health.chip >= .999f) continue;             // only the one that is flown always shows how it is
    if (f.act == Act::Dead || f.entering > 0 || Rifts::gone(f) || (world_->swarms(f) && f.bay == Bay::Gone) || (eyes && int(i) == me_) || (lens ? !world_->clearSight(lens->pos, views_[i].pos) : views_[i].seen < .5f)) continue;
    float over = 0;                                       // a swarm all over somebody: its name goes above theirs
    if (world_->swarms(f) && int(i) != me_) for (const Fighter& o : fighters) if (o.team != f.team && !o.fly && o.act != Act::Dead && views_[size_t(o.id)].seen > .5f) over = std::max(over, content_.looks[size_t(o.def)].height * .7f * smooth((1.8f - glm::distance(views_[size_t(o.id)].pos, views_[i].pos)) / .7f));
    if (!onScreen(ground(views_[i].pos, views_[i].up + content_.looks[size_t(f.def)].height + .6f + 2.6f * saturate(f.height) + over), at)) continue;
    if (mode_.versus && !eyes && at.y > 0) at.y = std::max(at.y, Hud::topOf(screen, at.x));      // clear of the scores
    const glm::vec2 room = Hud::barRoom(screen, f);       // bars of fighters standing together stack instead of covering each other
    for (size_t pass = 0; pass < placed.size(); ++pass)
      for (glm::vec3 other : placed) if (std::abs(at.x - other.x) < room.x && at.y > other.y - other.z && at.y - room.y < other.y) at.y = other.y - other.z;
    placed.emplace_back(at, room.y);
    hud_.bar(scene, at, screen, toneOf(int(i)), *world_, content_, f, views_[i].health, f.stunned > 0 ? "Stunned" : f.blinded > .3f ? "Blinded" : f.fly ? std::string() : secondOf(f) ? secondOf(f) : f.wild() ? std::string() : hud_.lies().name(int(i), 0, int(i) == me_ && !replaying() ? std::string("You") : crowd() ? nameOf(int(i)) : world_->def(f.def).name), f.stunned > 0 || f.blinded > .3f, f.team == fighters[size_t(me_)].team ? 0.f : world_->due(f, fighters[size_t(me_)]));
  }
  const auto alike = [&](const Fighter& f, glm::vec2 pos, int copy) {        // what only looks like somebody has a name and a health bar, too
    glm::vec2 at;
    if (!onScreen(ground(pos, content_.looks[size_t(f.def)].height + .6f), at)) return;
    if (mode_.versus && !eyes && at.y > 0) at.y = std::max(at.y, Hud::topOf(screen, at.x));
    const glm::vec2 room = Hud::barRoom(screen, f);
    for (size_t pass = 0; pass < placed.size(); ++pass)
      for (glm::vec3 other : placed) if (std::abs(at.x - other.x) < room.x && at.y > other.y - other.z && at.y - room.y < other.y) at.y = other.y - other.z;
    placed.emplace_back(at, room.y);
    hud_.bar(scene, at, screen, toneOf(f.id), *world_, content_, f, views_[size_t(f.id)].health, copy <= kFeints && f.stunned > 0 ? "Stunned" : copy <= kFeints && f.blinded > .3f ? "Blinded" : hud_.lies().name(f.id, copy, crowd() ? nameOf(f.id) : world_->def(f.def).name), copy <= kFeints && (f.stunned > 0 || f.blinded > .3f), copy <= kFeints ? world_->due(f, fighters[size_t(me_)]) : 0.f, copy);
  };
  if (!posed && !lens) {
    for (size_t i = 0; i < feints_.size() && i < fighters.size(); ++i) for (int n = 0; n < kFeints; ++n) if (feints_[i].there[n] > .5f && fighters[i].act != Act::Dead && views_[i].seen > .5f) alike(fighters[i], views_[i].pos + feints_[i].off[n], n + 1);
    for (const Thing& t : world_->things()) if (world_->kind(t).robes && !t.gone && t.owner >= 0 && t.team != me().team && inView(t.pos)) alike(fighters[size_t(t.owner)], t.pos, 5);
  }
  if (truth().window().owner == me_ && other_.on() && opened_ > .5f && !posed && !lens)          // who these outlines are
    for (size_t i = 0; i < other_.bodies.size(); ++i) {
      const Fighter& f = other_.world->fighters()[i];
      glm::vec2 at;
      if (int(i) == me_ || other_.bodies[i].empty() || f.act == Act::Dead || f.fly || f.wild() || !onScreen(ground(other_.views[i].pos, content_.looks[size_t(f.def)].height + .35f), at)) continue;
      Ui ui(scene, screen, uiScale(screen));
      ui.text(at / ui.k, past_ ? "now" : "5 seconds ago", {17, tone::with(tone::kBone, .92f), kNarrow, .05f, 1, 2});
    }
  if (!posed && !lens) pins(scene, screen);
  HudMode mode = mode_;
  if (nextCharacter_ >= 0) mode.loading = content_.defs[size_t(nextCharacter_ != character_ ? nextCharacter_ : nextOpponent_)].name;
  for (int s = 0; s < kInputSlots; ++s) if (input_.hold[s] && s != Attack && s != Dash && world_->chosen(fighters[size_t(me_)].def, s) > 1) mode.held = s;
  for (int s = 0; s < kInputSlots; ++s) mode.queued[s] = s != Attack && world_->queued(fighters[size_t(me_)], s);
  if (const auto all = cameras(); !all.empty()) {
    const Thing* t = watched();
    mode.cameras = int(all.size()), mode.camera = 1 + int(std::find(all.begin(), all.end(), t) - all.begin()), mode.through = lens != nullptr;
    mode.vivid = world_->vivid(*t);
  }
  for (size_t i = 0; i < fighters.size() && !eyes && !lens && !posed; ++i) {      // only those who can be seen, or the bar would tell where the others are
    glm::vec2 feet, head;
    if (fighters[i].act == Act::Dead || absent(fighters[i]) || int(i) == me_ || (fighters[i].fly && fighters[i].owner == me_) || Rifts::gone(fighters[i]) || views_[i].seen < .5f || (fighters[i].cover && fighters[i].team != me().team)) continue;
    if (onScreen(ground(views_[i].pos, views_[i].up), feet) && onScreen(ground(views_[i].pos, views_[i].up + content_.looks[size_t(fighters[i].def)].height), head)) {
      const float there = saturate(views_[i].seen * 2 - 1);
      mode.beside = std::max(mode.beside, Hud::coversPicture(screen, feet, head, !left_) * there);
      if (!fighters[i].wild()) mode.over = std::max(mode.over, Hud::covers(screen, feet, head) * there), mode.under = std::max(mode.under, Hud::hides(screen, feet, head) * there);
    }
  }
  if (glm::vec2 feet, head; !eyes && !lens && !posed && me().act != Act::Dead && onScreen(ground(views_[size_t(me_)].pos), feet) && onScreen(ground(views_[size_t(me_)].pos, 1.8f), head)) mode.over = std::max(mode.over, Hud::covers(screen, feet, head)), mode.beside = std::max(mode.beside, Hud::coversPicture(screen, feet, head, !left_));
  mode.left = left_, mode.scores = scores_, mode.again = seenAgain_, mode.report = &stats_.report();
  if (!replaying() && rounds_ + int(match_ != nullptr) > 0 && me().act == Act::Dead && (!crowd() || world_->phase() == Phase::RoundOver || down_ < 9)) mode.recap = &stats_.recap();
  for (const Fighter& f : fighters) mode.tones.push_back(toneOf(f.id));
  mode.marks = marks();
  mode.songs = songs_, mode.moves = moves_, mode.victor = winner, mode.drafting = input_.draft, mode.watching = eye_ == me_ ? -1 : eye_;
  if (input_.hold[Attack] || eyes) mode.pointer = glm::vec2(-1);      // in the middle of a fight nobody wants to read
  mode.practice = lesson_.on();
  if (world_->swarms(fighters[size_t(me_)])) for (int id : bodies_) {
    const Fighter& f = fighters[size_t(id)];
    const FighterView& v = views_[size_t(id)];
    mode.bodies.push_back({id, v.flash, v.alert, world_->bodyLeft(f), id != me_ && !f.along, id == nextFly_, v.pos});
  }
  for (const Emptied& e : emptied_) if (!mode.bodies.empty()) mode.bodies.insert(mode.bodies.begin() + std::ptrdiff_t(std::min(e.place, mode.bodies.size())), {-1, e.struck ? e.time : 0.f, 0, 0, false, false, {}});
  hud_.draw(scene, camera_, screen, content_, roster_, *world_, me_, mode);
  lesson(scene, screen);
}

void Game::logEvent(const Event& e) const {
  const double t = double(steps_) * World::kStep;
  auto name = [&](int id) { return id >= 0 ? world_->def(world_->fighters()[size_t(id)].def).name.c_str() : "nobody"; };
  switch (e.kind) {
    case EventKind::Clanged: std::printf("%.2f %s rang against %s at %.1f m/s\n", t, name(e.fighter), e.fx.c_str(), double(e.amount)); break;
    case EventKind::Moored: std::printf("%.2f %s is moored\n", t, name(e.fighter)); break;
    case EventKind::Launched: std::printf("%.2f %s launched at %.1f m/s\n", t, name(e.fighter), double(e.amount)); break;
    case EventKind::Tolled: std::printf("%.2f toll %.0f of %s\n", t, double(e.amount), name(e.fighter)); break;
    case EventKind::TollOver: std::printf("%.2f the knell of %s is %s after %.0f\n", t, name(e.fighter), e.pick ? "broken" : "over", double(e.amount)); break;
    case EventKind::CastStart: std::printf("%.2f cast %s %s\n", t, name(e.fighter), world_->def(e.def >= 0 ? e.def : world_->fighters()[size_t(e.fighter)].def).ability(e.slot, e.pick).name.c_str()); break;
    case EventKind::Hit: std::printf("%.2f hit %s -> %s %.0f %s (%.0f left)\n", t, name(e.fighter), name(e.other), double(e.amount), e.type == DamageType::Physical ? "physical" : "magical", double(world_->fighters()[size_t(e.other)].health)); break;
    case EventKind::DashStart: std::printf("%.2f dash %s, %.0f chained\n", t, name(e.fighter), double(e.amount)); break;
    case EventKind::HopMissed: std::printf("%.2f pressed too early %s\n", t, name(e.fighter)); break;
    case EventKind::Detonated: std::printf("%.2f went off %s %s\n", t, name(e.fighter), e.fx.c_str()); break;
    case EventKind::Noted: { const Fighter& f = world_->fighters()[size_t(e.fighter)]; std::printf("%.2f %s %s, note %d, %d steps from the beat, %d in a row\n", t, e.amount >= 3 ? "right on time" : e.amount >= 2 ? "close" : "wrong", name(e.fighter), e.note, -world_->toBeat(f), f.run); break; }
    case EventKind::Missed: std::printf("%.2f missed %s, note %d\n", t, name(e.fighter), e.note); break;
    case EventKind::Sung: std::printf("%.2f song over %s, %.0f%%, %d mistakes\n", t, name(e.fighter), double(e.amount) * 100, e.note); break;
    case EventKind::Moved: std::printf("%.2f moved %s %.1f m by %s of %s\n", t, name(e.fighter), double(e.amount), e.fx.c_str(), name(e.other)); break;
    case EventKind::Passed: std::printf("%.2f %s of %s went through a portal\n", t, e.fx.c_str(), name(e.fighter)); break;
    case EventKind::Refitting: std::printf("%.2f %s is off the page\n", t, name(e.fighter)); break;
    case EventKind::Fitted: std::printf("%.2f %s built in %s x%.0f\n", t, name(e.fighter), e.fx.c_str(), double(e.amount)); break;
    case EventKind::Seized: std::printf("%.2f %s overheated\n", t, name(e.fighter)); break;
    case EventKind::Cooled: std::printf("%.2f %s has cooled down\n", t, name(e.fighter)); break;
    case EventKind::Inbound: std::printf("%.2f %s comes back at %.1f %.1f in %.1f s\n", t, name(e.fighter), double(e.pos.x), double(e.pos.y), double(e.amount)); break;
    case EventKind::Arrived: std::printf("%.2f %s is back\n", t, name(e.fighter)); break;
    case EventKind::Gathered: std::printf("%.2f gathered by %s at %.1f %.1f\n", t, name(e.fighter), double(e.pos.x), double(e.pos.y)); break;
    case EventKind::Blinded: std::printf("%.2f blinded %s for %.2f s\n", t, name(e.other), double(e.amount)); break;
    case EventKind::Startled: std::printf("%.2f %s takes %s by surprise, x%.0f\n", t, name(e.fighter), name(e.other), double(e.amount)); break;
    case EventKind::Afflicted: std::printf("%.2f %s has %s x%.0f from %s\n", t, name(e.other), e.fx.c_str(), double(e.amount), name(e.fighter)); break;
    case EventKind::WeaponSwap: std::printf("%.2f swap %s, %.0f shots\n", t, name(e.fighter), double(e.amount)); break;
    case EventKind::RageFull: std::printf("%.2f full rage %s\n", t, name(e.fighter)); break;
    case EventKind::RageOver: std::printf("%.2f calm again %s\n", t, name(e.fighter)); break;
    case EventKind::Reload: std::printf("%.2f reload %s, %.2f s\n", t, name(e.fighter), double(e.amount)); break;
    case EventKind::EchoStart: std::printf("%.2f shadow of %s\n", t, name(e.fighter)); break;
    case EventKind::Purged: std::printf("%.2f shrugged off %s %.0f\n", t, name(e.fighter), double(e.amount)); break;
    case EventKind::Executed: std::printf("%.2f executed %s\n", t, name(e.other)); break;
    case EventKind::Picked: std::printf("%.2f picked %s slot %d choice %.0f\n", t, name(e.fighter), e.slot, double(e.amount)); break;
    case EventKind::Placed: std::printf("%.2f placed %s %s at %.1f %.1f\n", t, name(e.fighter), e.fx.c_str(), double(e.pos.x), double(e.pos.y)); break;
    case EventKind::Sprung: std::printf("%.2f sprung %s\n", t, e.fx.c_str()); break;
    case EventKind::Gone: std::printf("%.2f %s %s\n", t, e.amount == 2 ? "destroyed" : e.amount == 3 ? "taken" : e.amount == 4 ? "rolling" : "over", e.fx.c_str()); break;
    case EventKind::Charged: std::printf("%.2f %s %s\n", t, e.amount >= 1 ? "fully charged" : "charging", name(e.fighter)); break;
    case EventKind::Returned: std::printf("%.2f has the weapon back %s\n", t, name(e.fighter)); break;
    case EventKind::Swallowed: std::printf("%.2f swallowed a shot %s\n", t, e.fx.c_str()); break;
    case EventKind::Reflected: std::printf("%.2f reflected by %s\n", t, e.fx.c_str()); break;
    case EventKind::Summoned: std::printf("%.2f summoned %s\n", t, name(e.fighter)); break;
    case EventKind::Expired: std::printf("%.2f gone again %s\n", t, world_->def(int(e.amount)).name.c_str()); break;
    case EventKind::Tribute: std::printf("%.2f tribute %s\n", t, world_->def(int(e.amount)).name.c_str()); break;
    case EventKind::Smashed: std::printf("%.2f %s broke crate %d\n", t, name(e.fighter), e.other); break;
    case EventKind::Earned: std::printf("%.2f %s earned %.0f\n", t, name(e.fighter), double(e.amount)); break;
    case EventKind::Drew: std::printf("%.2f drew %s %s, %.0f in hand\n", t, name(e.fighter), world_->def(e.def).ability(e.slot, e.pick).name.c_str(), double(e.amount)); break;
    case EventKind::Discarded: std::printf("%.2f gave up %s %s\n", t, name(e.fighter), world_->def(e.def).ability(e.slot, e.pick).name.c_str()); break;
    case EventKind::Offered: std::printf("%.2f new cards for %s\n", t, name(e.fighter)); break;
    case EventKind::Drafted: std::printf("%.2f drafted %s %s, %.0f in the deck\n", t, name(e.fighter), world_->def(e.def).ability(e.slot, e.pick).name.c_str(), double(e.amount)); break;
    case EventKind::Grown: std::printf("%.2f grown %s to %.0f at %.1f %.1f\n", t, name(e.fighter), double(e.amount), double(e.pos.x), double(e.pos.y)); break;
    case EventKind::Perched: std::printf("%.2f on a card %s %.0f\n", t, name(e.fighter), double(e.amount)); break;
    case EventKind::Became: std::printf("%.2f became %s\n", t, world_->def(int(e.amount)).name.c_str()); break;
    case EventKind::Answered: std::printf("%.2f %s answered %s\n", t, name(e.fighter), name(e.other)); break;
    case EventKind::Reaped: std::printf("%.2f %s opened %.0f cuts on %s\n", t, name(e.fighter), double(e.amount), name(e.other)); break;
    case EventKind::Rolled: std::printf("%.2f %s knocked away %s\n", t, name(e.fighter), e.fx.c_str()); break;
    case EventKind::Slammed: std::printf("%.2f %s ran %s into a wall\n", t, name(e.fighter), name(e.other)); break;
    case EventKind::Aided:
      if (e.fx == "found") std::printf("%.2f found %s %s %d\n", t, name(e.fighter), world_->def(e.def).ability(e.slot, e.pick).id.c_str(), int(e.amount));
      else std::printf("%.2f aided %s %s %.1f\n", t, name(e.fighter), e.fx.c_str(), double(e.amount));
      break;
    case EventKind::ShopOpened: 
      if (world_->market() == Market::Draft) for (const Fighter& f : world_->fighters()) {
        std::string all;
        for (const uint8_t i : f.choices) if (i) all += " " + world_->shop().items[size_t(i - 1)].id;
        if (!all.empty()) std::printf("%.2f draft for %s:%s\n", t, name(f.id), all.c_str());
      } else {
        std::printf("%.2f shop opens, gold", t);
        for (int i = 0; i < fighting_; ++i) std::printf(" %d", world_->fighters()[size_t(i)].gold);
        std::printf("\n");
      }
      break;
    case EventKind::ShopClosed: std::printf("%.2f shop closes\n", t); break;
    case EventKind::Bought: std::printf("%.2f bought %s %s for %.0f\n", t, name(e.fighter), e.fx.c_str(), double(e.amount)); break;
    case EventKind::Sold: std::printf("%.2f sold %s %s for %.0f\n", t, name(e.fighter), e.fx.c_str(), double(e.amount)); break;
    case EventKind::Fused: std::printf("%.2f fused %s %s\n", t, name(e.fighter), e.fx.c_str()); break;
    case EventKind::Quested: std::printf("%.2f quest done %s %s\n", t, name(e.fighter), e.fx.c_str()); break;
    case EventKind::Hatched: std::printf("%.2f hatched %s boon %d x%.2f\n", t, name(e.fighter), e.pick, double(e.amount)); break;
    case EventKind::ItemUsed: std::printf("%.2f used %s %s\n", t, name(e.fighter), e.fx.c_str()); break;
    case EventKind::ItemSprung: std::printf("%.2f went off %s %s\n", t, name(e.fighter), e.fx.c_str()); break;
    case EventKind::Maddened: std::printf("%.2f %s goes mad over %s, act %d\n", t, name(e.fighter), name(e.other), e.pick); break;
    case EventKind::Entranced: std::printf("%.2f %s sees %s without the mask\n", t, name(e.fighter), name(e.other)); break;
    case EventKind::Woken: std::printf("%.2f %s is itself again\n", t, name(e.fighter)); break;
    case EventKind::Scripting: std::printf("%.2f %s writes a script for %s\n", t, name(e.fighter), name(e.other)); break;
    case EventKind::Shelved: std::printf("%.2f %s has written nothing\n", t, name(e.fighter)); break;
    case EventKind::Scripted: std::printf("%.2f %s may not use %s for %.1f s\n", t, name(e.other), world_->def(world_->fighters()[size_t(e.other)].def).abilities[e.pick].name.c_str(), double(e.amount)); break;
    case EventKind::OffScript: std::printf("%.2f %s has done it anyway\n", t, name(e.other)); break;
    case EventKind::Beheld: std::printf("%.2f %s has struck the mask of %s\n", t, name(e.other), name(e.fighter)); break;
    case EventKind::Death: std::printf("%.2f death %s by %s\n", t, name(e.fighter), name(e.other)); break;
    case EventKind::Respawn: std::printf("%.2f respawn %s\n", t, name(e.fighter)); break;
    case EventKind::RoundStart:
      std::printf("%.2f round start\n", t);
      for (const Crate& c : world_->boxes()) std::printf("%.2f crate %d at %.1f %.1f\n", t, c.id, double(c.pos.x), double(c.pos.y));
      break;
    case EventKind::RoundWon:
      std::printf("%.2f round won by %s, score", t, name(e.fighter));
      for (int i = 0; i < world_->sides(); ++i) std::printf("%c%d", i ? ':' : ' ', world_->score(i));
      std::printf("\n");
      break;
    default: return;
  }
  std::fflush(stdout);
}
}
