#include "game.h"
#include <algorithm>
#include <cmath>
#include "sounds.h"
#include "ui.h"
// What everybody knows of the prize in the middle, and the calls of teammates. The picture never tells more than the player can see: whether
// the prize is still there, or somebody is taking it, shows only to whoever looks at the place.
namespace vor {
namespace {
constexpr float kPingLife = 5, kPingAgain = .7f;
const glm::vec3 kGold(1.f, .74f, .28f), kBalm(.52f, .95f, .72f);
glm::vec3 shine(int kind) { return kind == Prize::Shrine ? kBalm : kGold; }
}

bool Game::teamed() const {
  const auto& all = world_->fighters();
  return std::any_of(all.begin(), all.end(), [&](const Fighter& f) { return f.id != me_ && f.brain != Brain::Creature && f.team == me().team; });
}
bool Game::prizeInView() const {
  const PrizeDef& d = world_->arena().prize;
  const glm::vec2 from = me().pos;
  return inView(d.pos) || inView(d.pos + safeDir(from - d.pos, {1, 0}) * d.radius * .7f);      // something may stand in the very middle
}
void Game::call(bool help) {
  if (!teamed() || world_->phase() != Phase::Fighting || me().act == Act::Dead || calling_ > 0) return;
  calling_ = kPingAgain, order_ = help ? kHelpMe : kGoThere;
}

bool Game::middle(const Event& e) {
  if (e.kind == EventKind::Promised) { prizeSoon_ = World::kPrizeWarning; if (sounds_) sounds_->flat("prize", "promised"); return true; }
  if (e.kind == EventKind::Prized) {
    prizeSoon_ = 0, prize_ = e.pick;
    hud_.herald(e.pick == Prize::Shrine ? "THE SHRINE WAKES" : "THE HOARD LIES OPEN", e.pick == Prize::Shrine ? "In the middle: health, speed and strength for whoever holds the circle" : "In the middle: gold for whoever holds the circle", glm::vec4(glm::mix(shine(e.pick), glm::vec3(1), .25f), 1));
    if (sounds_) sounds_->flat("prize", e.pick == Prize::Shrine ? "shrine" : "hoard");
    return true;
  }
  const auto& all = world_->fighters();
  const bool known = e.fighter >= 0 && size_t(e.fighter) < all.size(), ours = known && all[size_t(e.fighter)].team == me().team;
  if (e.kind == EventKind::Claimed) {
    if (!known || (!ours && !prizeInView())) return true;         // nobody hears of it from far away
    prize_ = 0, prizeTaken_ = 1;
    prizeColor_ = shine(e.pick);
    hud_.note(e.fighter == me_ ? "The prize is yours" : (ours ? nameOf(e.fighter) + " took the prize for you all" : crowd() ? nameOf(e.fighter) + " took the prize" : "Your opponent took the prize"), ours ? prizeColor_ : glm::vec3(.92f, .45f, .36f));
    if (sounds_) sounds_->flat("prize", ours ? "taken" : "lost");
    camera_.shake(.15f * nearness(e.pos));
    if (const FighterView& taker = views_[size_t(e.fighter)]; taker.seen > .5f) effects_.reward(ground(world_->arena().prize.pos, world_->arena().prize.height), taker.pos, shine(e.pick), e.pick == Prize::Hoard), views_[size_t(e.fighter)].manner.begin(Gesture::Raise);
    return true;
  }
  if (e.kind != EventKind::Pinged) return false;
  if (!ours) return true;
  std::erase_if(pings_, [&](const Ping& p) { return p.by == e.fighter; });
  pings_.push_back({e.pos, e.fighter, e.pick != 0, 0});
  FighterView& caller = views_[size_t(e.fighter)];
  if (all[size_t(e.fighter)].castSlot < 0) caller.manner.begin(e.pick ? Gesture::Raise : Gesture::Point, wrapAngle(angleOf(e.pos - caller.pos) - caller.facing));
  if (sounds_) sounds_->flat("ping", e.pick ? "help" : "go");
  if (e.fighter != me_) hud_.note(nameOf(e.fighter) + (e.pick ? " needs help" : " calls you"), e.pick ? glm::vec3(1.f, .55f, .40f) : glm::vec3(.62f, .86f, .78f));
  return true;
}
void Game::updateMiddle(float dt) {
  if (world_->phase() != Phase::Fighting) prize_ = 0, prizeSoon_ = 0, pings_.clear();
  prizeSoon_ = std::max(0.f, prizeSoon_ - dt), prizeTaken_ = std::max(0.f, prizeTaken_ - dt / .8f), calling_ = std::max(0.f, calling_ - dt);
  if (prize_ && world_->phase() == Phase::Fighting && prizeInView()) prize_ = world_->prize().kind;       // somebody was here before
  if (prize_ && world_->outside(world_->arena().prize.pos)) prize_ = 0;      // the hunger has it
  prizeShown_ = approach(prizeShown_, prize_ ? 1.f : 0.f, dt / .5f);
  if (prize_) prizeColor_ = shine(prize_);
  for (Ping& p : pings_) p.age += dt;
  std::erase_if(pings_, [&](const Ping& p) { return p.age > kPingLife; });
}

void Game::middle(FrameScene& scene) const {
  const PrizeDef& d = world_->arena().prize;
  if (world_->prizes() && (prizeShown_ > 0 || prizeSoon_ > 0 || prizeTaken_ > 0)) {
    const glm::vec3 c = prizeColor_, at = ground(d.pos, d.height + .10f * std::sin(time_ * 1.7f));
    const float on = smooth(prizeShown_), soon = prizeSoon_ > 0 ? .5f + .5f * std::sin(time_ * 4) : 0.f, burst = prizeTaken_;
    scene.decals.push_back({DecalShape::Ring, d.pos, 0, {d.radius, .10f}, glm::vec4(glm::mix(c, kGold, soon), .25f * soon + .75f * on), 1});
    if (on > 0) {
      const float beat = .85f + .15f * std::sin(time_ * 2.6f);
      scene.decals.push_back({DecalShape::Disc, d.pos, 0, {d.radius, 0}, glm::vec4(c * .30f, .22f * on), 1});
      Energy orb;
      orb.kind = Energy::Orb, orb.pos = at, orb.half = glm::vec2(.42f * on), orb.color = glm::vec4(c * 1.4f, 1), orb.core = glm::mix(c, glm::vec3(1), .6f) * 2.2f, orb.amount = on, orb.seed = 3;
      scene.energies.push_back(orb);
      scene.lights.push_back({at, d.radius + 3.5f, c * 5.5f * beat * on});
      scene.particles.push_back({at, 1.5f * beat, glm::vec4(c * .45f, .55f * on)});
      for (int i = 0; i < 26; ++i) {               // motes that rise out of the circle and turn around it
        const float t = std::fmod(time_ * (.16f + .05f * float(i % 4)) + float(i) * .377f, 1.f), a = float(i) * 2.4f + time_ * .35f, r = d.radius * (.35f + .62f * std::fmod(float(i) * .618f, 1.f)) * (1 - .45f * t);
        scene.particles.push_back({ground(d.pos + dirOf(a) * r, .1f + t * (d.height + 1.1f)), .035f + .02f * float(i % 3), glm::vec4(glm::mix(c, glm::vec3(1), .35f) * 3.f, on * std::sin(t * kPi))});
      }
      const Prize& p = world_->prize();
      const auto& all = world_->fighters();
      bool seen = p.team == me().team;             // who takes it shows only together with somebody
      for (size_t i = 0; i < all.size(); ++i) seen |= all[i].team == p.team && views_[i].seen > .5f && glm::distance(all[i].pos, d.pos) <= d.radius;
      if (p.held > 0 && seen && prizeInView()) scene.decals.push_back({DecalShape::Ring, d.pos, 0, {d.radius - .22f, .26f}, glm::vec4(teamColor(p.team) * 1.6f, .95f), saturate(p.held / Prize::kHold)});
    }
    if (burst > 0) scene.decals.push_back({DecalShape::Ring, d.pos, 0, {d.radius * (1 + .5f * (1 - burst)), .22f * burst}, glm::vec4(c * 2.f, burst), 1}), scene.lights.push_back({at, 8, c * 9.f * burst});
  }
  for (const Ping& p : pings_) {
    const glm::vec3 c = p.help ? glm::vec3(1.f, .36f, .22f) : glm::vec3(.36f, .90f, .74f);
    const float fade = saturate((kPingLife - p.age) / .6f);
    for (const float late : {0.f, .5f}) {
      const float t = std::fmod(p.age * 1.1f + late, 1.f);
      scene.decals.push_back({DecalShape::Ring, p.pos, 0, {.3f + 1.5f * t, .10f}, glm::vec4(c * 1.5f, (1 - t) * fade), 1});
    }
    scene.decals.push_back({DecalShape::Disc, p.pos, 0, {.22f, 0}, glm::vec4(c * 1.6f, fade), 1});
    for (int i = 0; i < 7; ++i) scene.particles.push_back({ground(p.pos, .3f + .36f * float(i)), .16f - .014f * float(i), glm::vec4(c * (1.6f - .16f * float(i)), .8f * fade)});
    scene.lights.push_back({ground(p.pos, .8f), 3.5f, c * 2.f * fade});
  }
}
// The same for the small map and the edges of the screen.
std::vector<HudMode::Mark> Game::marks() const {
  std::vector<HudMode::Mark> out;
  if (world_->prizes() && (prize_ || prizeSoon_ > 0)) out.push_back({world_->arena().prize.pos, glm::vec4(glm::mix(prize_ ? prizeColor_ : kGold, glm::vec3(1), .15f), prize_ ? 1.f : .45f + .45f * std::sin(time_ * 5)), "", prize_ ? 0.f : prizeSoon_});
  for (const Ping& p : pings_) {
    const float fade = saturate((kPingLife - p.age) / .6f);
    out.push_back({p.pos, p.help ? glm::vec4(1.f, .47f, .33f, fade) : glm::vec4(.48f, .92f, .78f, fade), p.by == me_ ? "You" : nameOf(p.by), 0});
  }
  return out;
}
}
