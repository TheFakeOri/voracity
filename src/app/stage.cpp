#include "stage.h"
#include <glm/gtc/matrix_transform.hpp>
#include "pendulum.h"
#include "platform.h"
#include "serpent.h"
#include "ui.h"
namespace vor {
namespace {
constexpr float kSlab = .225f;                   // the top of the dais, see tools/make_stage.py
constexpr float kApart = 1.32f;                  // two fighters stand this far from the middle
}

bool Performer::busy(const Content& c) const {
  if (def_ < 0 || cue_ != Cue::None || wanted_ >= 0) return true;
  return c.kits[size_t(def_)] ? actor_.busy() : left_ > 0;
}
void Performer::play(int clip, float duration, bool stay) {
  if (clip < 0) return;
  clipNow_ = clip, left_ = stay ? 1e9f : duration, stay_ = stay;
  anim_.play(clip, ++key_, duration, false);
}
void Performer::perform(const Content& c) {
  const CharacterLook& look = c.looks[size_t(def_)];
  const CharacterDef& def = c.defs[size_t(def_)];
  const Kit* kit = c.kits[size_t(def_)].get();
  const Cue cue = cue_;
  cue_ = Cue::None;
  fell_ = cue == Cue::Fall;
  if (cue != Cue::None) won_ = cue == Cue::Win, cheers_ = .5f;
  const auto named = [&](const std::string& name) { for (size_t i = 0; i < look.info.size(); ++i) if (look.info[i].name == name) return int(i); return -1; };
  const auto clip = [&](int i, bool stay = false) {
    if (i < 0) return;
    if (!kit) play(i, look.info[size_t(i)].duration, stay);
  };
  switch (cue) {
    case Cue::Enter:
      if (kit && kit->enter.drop <= 0) actor_.begin(kit->enter, facing_);
      break;
    case Cue::Win:
      if (kit && !kit->win.clips.empty()) actor_.begin(kit->win, facing_);
      else clip(named(clip_));
      break;
    case Cue::Fall:
      if (kit) actor_.hold(kit->death, false);
      else clip(look.clips.death, true);
      break;
    case Cue::Ability: {
      const AbilityDef& a = def.ability(slot_, pick_);
      if (!a.exists()) break;
      if (kit) {
        const Weapon* weapon = slot_ == Attack && size_t(pick_) < kit->weapons.size() ? &kit->weapons[size_t(pick_)] : nullptr;
        if (const Move* m = weapon ? &weapon->fire : kit->ability(a.id)) actor_.begin(*m, facing_, 1, weapon ? weapon->ownFire : ClipRef{}, true);
      } else if (look.clips.ability[slot_].clip >= 0) play(look.clips.ability[slot_].clip, look.clips.ability[slot_].duration);
      break;
    }
    case Cue::None: break;
  }
}
void Performer::update(const Content& c, float dt, float facing) {
  facing_ = facing, idle_ += dt;
  if (wanted_ >= 0) {                            // the last one goes, then the next one comes
    shown_ = def_ < 0 ? 0 : std::max(0.f, shown_ - dt / .16f);
    if (shown_ <= 0 && c.ready(wanted_)) {
      const Cue cue = cue_;
      const std::string clip = clip_;
      const int slot = slot_, pick = pick_, def = wanted_;
      *this = {};
      def_ = def, cue_ = cue, clip_ = clip, slot_ = slot, pick_ = pick, facing_ = facing;
      actor_.reset(c.kits[size_t(def)].get(), facing);
      static uint32_t came = 0;
      eyes_ = ++came;
      manner_.reset(&c.looks[size_t(def)].rig, came);
    }
  } else if (def_ >= 0) shown_ = std::min(1.f, shown_ + dt / .45f);
  if (def_ < 0) return;
  const bool turns = cue_ == Cue::Win && c.defs[size_t(def_)].flat;               // a plane is seen the right way up before it loops
  if (cue_ != Cue::None && (shown_ > (turns ? .99f : .25f) || cue_ == Cue::Fall)) perform(c);
  const CharacterLook& look = c.looks[size_t(def_)];
  if (actor_.ready()) {
    std::vector<Actor::Cue> ignored;
    actor_.update({{0, 0}, facing, false}, 0, dt, ignored);
  } else {
    left_ -= dt;
    if (left_ <= 0) anim_.play(look.clips.idle, 0, look.clips.idle >= 0 ? look.info[size_t(look.clips.idle)].duration : 0, true);
    anim_.advance(dt, 1);
  }
  const Kit* kit = c.kits[size_t(def_)].get();
  const int idle = actor_.ready() ? actor_.idles() : look.clips.idle;
  Manner::Now now;                               // it breathes, shifts its weight and sets its feet when it is turned round, as in a fight
  now.scale = look.scale, now.facing = (actor_.ready() ? actor_.facing() : facing) + look.yaw, now.chest = facing, now.down = fell_;
  now.lefty = kit && !kit->carried.empty(), now.joined = now.lefty || (size_t(idle) < look.rig.apart.size() && look.rig.apart[size_t(idle)] < .36f * look.rig.tall / 1.68f);
  now.still = !fell_ && (actor_.ready() ? !actor_.whole() : left_ <= 0), now.free = !fell_ && (actor_.ready() ? !actor_.busy() : left_ <= 0);
  if (won_ && now.free && !manner_.doing() && (cheers_ -= dt) <= 0) manner_.begin((key_ + int(idle_)) % 3 ? Gesture::Cheer : Gesture::Raise), cheers_ = 3.2f + 1.5f * std::fmod(idle_, 1.f);
  manner_.update(now, dt);
}
void Performer::emit(const Content& c, std::vector<Instance>& out, glm::vec3 at, glm::vec3 rim) const {
  if (def_ < 0 || shown_ <= 0) return;
  const CharacterLook& look = c.looks[size_t(def_)];
  Instance i;
  i.model = look.model, i.rim = rim, i.dissolve = 1 - shown_, i.dye = dyeOf(dye_);
  i.blink = fell_ ? 1.f : blinking(idle_, eyes_);
  const float up = actor_.ready() ? std::min(.8f, actor_.height()) : 0.f, facing = actor_.ready() ? actor_.facing() : facing_;
  i.transform = glm::scale(glm::rotate(glm::translate(glm::mat4(1), at + glm::vec3(0, up, 0)), facing + look.yaw, glm::vec3(0, 1, 0)), glm::vec3(c.defs[size_t(def_)].swarm.exists() ? 1.f : look.scale));      // one of a swarm is shown large, or nobody could see what it looks like
  if (actor_.ready()) actor_.pose(i);
  else anim_.apply(i);
  manner_.apply(i);
  if (c.defs[size_t(def_)].rage.exists()) i.glow = .25f;
  if (const Kit* kit = c.kits[size_t(def_)].get(); kit && !kit->coil.pieces.empty()) {      // reared up over its own coils
    const CoilLook& look = kit->coil;
    constexpr float kTall = 1.05f, kHead = .74f, kInner = .66f, kPitch = .125f;
    i.transform = glm::scale(glm::translate(glm::mat4(1), glm::vec3(std::sin(facing), 0, std::cos(facing)) * -.50f + glm::vec3(0, kTall, 0)) * i.transform, glm::vec3(kHead));
    i.glow = .5f;
    Lie lie;
    lie.length = 11.f, lie.thick = .36f, lie.head = kHead, lie.neck = 2.3f;
    lie.line = [&](float s) {                    // straight back from the head, then round and round outwards
      const float a = std::max(0.f, s - .45f), wound = (std::sqrt(kInner * kInner + 2 * kPitch * a) - kInner) / kPitch, r = kInner + kPitch * wound, far = std::min(1.f, a / 1.2f);
      const glm::vec2 round = dirOf(facing + kPi + wound) * r, back = dirOf(facing) * (-.50f - s);
      return at + ground(glm::mix(back, round, smooth(far)), 0);
    };
    lie.gone = [&](float) { return 1 - shown_; };
    lie.glow = [&](float s) { return .5f + .22f * std::sin(idle_ * 1.7f - s * .9f); };
    emitBody(*c.renderer, look, i, lie, out);
  }
  if (const Kit* kit = c.kits[size_t(def_)].get(); kit && kit->bell.clapper >= 0 && actor_.ready()) {      // the clapper lies beside whoever drags one along
    glm::mat4 m;
    Pendulum::Drive d;
    d.pos = {at.x, at.z}, d.looks = facing, d.low = at.y, d.bob = d.pos + dirOf(facing - 1.25f) * .92f, d.rope = 2.35f;
    d.hand = c.renderer->nodeTransform(i, kit->handNode, m) ? glm::vec3(m[3]) : at + glm::vec3(0, 1.1f, 0);
    Pendulum lying;
    lying.drape(d), lying.emit(kit->bell, out, i, 1);
  }
  out.push_back(i);
  std::vector<uint8_t> hand;                    // some of everything in the deck
  if (const DeckDef& deck = c.defs[size_t(def_)].deck; deck.exists()) for (size_t n = 0; n < size_t(deck.hand); ++n) hand.push_back(uint8_t(deck.cards[n * deck.cards.size() / size_t(deck.hand)].code));
  actor_.holding(out, int(out.size()) - 1, hand);
}

void Stage::load(Content& c) {
  std::string problem;
  const ModelId dais = c.renderer->loadModel("models/menu/dais.glb", problem);
  if (dais < 0) logLine("the menu goes without its stage: " + problem);
  else { Instance i; i.model = dais; set_.push_back(i); }
  const ModelId fang = c.renderer->loadModel("models/menu/fang.glb", problem);
  if (fang < 0) logLine("the menu goes without its teeth: " + problem);
  else {
    // Two rows like a jaw, open towards the camera.
    Random r(5);
    const auto row = [&](float radius, int n, float from, float to, float size) {
      for (int k = 0; k < n; ++k) {
        const float a = glm::mix(from, to, (float(k) + r.range(-.16f, .16f)) / float(n - 1)), s = size * r.range(.72f, 1.16f), d = radius * r.range(.93f, 1.08f);
        Instance i; i.model = fang;
        glm::mat4 m = glm::translate(glm::mat4(1), glm::vec3(std::sin(a) * d, 0, std::cos(a) * d));
        m = glm::rotate(m, a + kPi + r.range(-.16f, .16f), glm::vec3(0, 1, 0));
        i.transform = glm::scale(glm::rotate(m, r.range(-.05f, .10f), glm::vec3(1, 0, 0)), glm::vec3(s * r.range(.88f, 1.1f), s, s));
        set_.push_back(i);
      }
    };
    row(4.7f, 11, .30f * kPi, 1.70f * kPi, .62f);
    row(7.4f, 13, .34f * kPi, 1.66f * kPi, 1.12f);
    row(11.5f, 13, .40f * kPi, 1.60f * kPi, 1.9f);
  }
  now_ = from_ = viewOf(shot_);
}

Stage::View Stage::viewOf(Shot s) const {
  switch (s) {
    case Shot::Title: return {{0, .75f, 6.9f}, {0, 1.72f, 0}, .60f, 0};
    case Shot::Menu: return {{-.55f, 1.25f, 4.55f}, {0, 1.30f, 0}, .56f, .40f};
    case Shot::Pick: return {{0, 1.32f, 5.3f}, {0, 1.02f, 0}, .54f, -.02f};
    case Shot::Versus: return {{0, 1.05f, 6.1f}, {0, 1.32f, 0}, .52f, 0};
    case Shot::Lobby: return {{0, 1.35f, 10.2f}, {0, .78f, 0}, .52f, 0};       // above the cards, see kPerMetre and kFeet
    case Shot::Portrait: { const glm::vec3 at(face.x, kSlab + face.y, 0); return {at + glm::vec3(0, .06f, 3.4f), at, 2 * std::atan(face.z / 2 / 3.4f), 0}; }
    case Shot::Results:
      if (roomy_) return {{.7f, 1.35f, 6.6f}, {0, 1.62f, 0}, .56f, .46f};             // room for a loop
      return {{.5f, .95f, 4.7f}, {0, 1.28f, 0}, .56f, .46f};
  }
  return {};
}
void Stage::shot(Shot s, bool cut, bool roomy) {
  if (s == shot_ && !cut) return;
  shot_ = s, roomy_ = roomy;
  from_ = now_;
  moved_ = cut ? 1 : 0;
  if (cut) now_ = from_ = viewOf(s);
  turn = 0;
}
void Stage::update(const Content& c, float dt, glm::vec2 pointer) {
  time_ += dt;
  moved_ = std::min(1.f, moved_ + dt / 1.05f);
  const View to = viewOf(shot_);
  const float t = moved_ * moved_ * moved_ * (moved_ * (moved_ * 6 - 15) + 10);
  now_ = {glm::mix(from_.eye, to.eye, t), glm::mix(from_.target, to.target, t), glm::mix(from_.fov, to.fov, t), glm::mix(from_.side, to.side, t)};
  sway_ += (glm::clamp(pointer, glm::vec2(-1), glm::vec2(1)) - sway_) * damp(2.2f, dt);
  const float inward = .62f;                     // the two of a pair look at each other and a little towards the camera
  const bool both = pair();
  pairShown_ = approach(pairShown_, both ? 1.f : 0.f, dt / .7f);
  const bool wide = !both && shot_ != Shot::Portrait && one.wanted() >= 0 && c.defs[size_t(one.wanted())].flat;       // a plane from the front is all wings
  one.update(c, dt, both ? inward + .25f : (shot_ == Shot::Menu ? -.34f : shot_ == Shot::Results ? -.26f : shot_ == Shot::Portrait ? .30f : 0.f) + (wide ? -.85f : 0.f) + turn);
  if (both || two.here()) two.update(c, dt, -inward - .25f);
  if (!both && pairShown_ <= 0) two.clear();
  const bool lobby = shot_ == Shot::Lobby;
  crewShown_ = approach(crewShown_, lobby ? 1.f : 0.f, dt / .5f);
  for (Place& p : crew) {
    if (!p.who.here()) p.x = p.aim;
    p.x += (p.aim - p.x) * damp(7, dt);
    if (lobby) p.who.update(c, dt, -p.x * .13f); else p.who.clear(), p.seat = 0;
  }
  while (embers_.size() < 70) embers_.push_back({{random_.range(-6, 6), random_.range(0, 5), random_.range(-7, 3)}, {0, 0, 0}, random_.range(0, 3), random_.range(4, 9), random_.range(.010f, .026f)});
  for (Ember& e : embers_) {
    e.age += dt;
    e.vel = {.16f * wobble(time_ * .7f + e.life * 9, 1.f) + .05f, .22f + .1f * wobble(time_ * .5f, e.life * 3), .1f * wobble(time_ * .6f, e.size * 900)};
    e.pos += e.vel * dt;
    if (e.age > e.life) e = {{random_.range(-6, 6), random_.range(-.2f, 2.5f), random_.range(-7, 3)}, {0, 0, 0}, 0, random_.range(4, 9), random_.range(.010f, .026f)};
  }
}
void Stage::build(FrameScene& s, const Content& c, glm::vec2 screen) const {
  s.time = time_;
  // The target moves aside by turning the camera's plane, so that menus have room next to the fighter.
  Camera cam;
  cam.fovY = now_.fov;
  const float aspect = screen.x / screen.y;
  if (pair() && aspect < 1.6f) cam.fovY *= std::min(1.5f, 1.6f / aspect);        // both stay in the picture of a narrow window
  if (shot_ == Shot::Lobby && aspect < 16.f / 9) cam.fovY = 2 * std::atan(std::tan(cam.fovY / 2) * 16 / 9 / aspect);       // as the units of a menu do
  const glm::vec3 look = glm::normalize(now_.target - now_.eye), right = glm::normalize(glm::cross(look, glm::vec3(0, 1, 0))), up = glm::cross(right, look);
  const float far = glm::length(now_.target - now_.eye), aside = now_.side * std::min(1.f, aspect / 1.6f) * 2 * far * std::tan(cam.fovY / 2);
  const glm::vec3 drift = (right * (sway_.x * .16f + .05f * std::sin(time_ * .21f)) + up * (sway_.y * .07f + .03f * std::sin(time_ * .29f))) * (1 - .8f * crewShown_);      // everybody stays over their card
  cam.eye = now_.eye - right * aside + drift;
  cam.target = now_.target - right * aside + drift * .35f;
  cam.nearZ = .1f, cam.farZ = 60;
  s.camera = cam;
  Environment& e = s.env;
  e = {};
  e.sunDir = glm::normalize(glm::vec3(.50f, -.95f, -.62f));
  e.sunColor = glm::vec3(3.5f, 3.05f, 2.6f) * 1.15f;
  e.iblIntensity = .22f, e.skyTint = {.60f, 1.02f, 2.05f};       // the evening sky of the arena, turned to night
  e.exposure = 1.1f, e.fogDensity = .085f, e.fogColor = {.0105f, .0125f, .0165f};
  e.vignette = .42f;
  s.vision = {};
  for (const Instance& i : set_) s.instances.push_back(i);
  if (crewShown_ > 0 && !set_.empty()) {         // the slab has room for all of them
    glm::mat4& m = s.instances[s.instances.size() - set_.size()].transform;
    m = glm::scale(m, glm::vec3(1 + .9f * smooth(crewShown_), 1, 1 + .15f * smooth(crewShown_)));
  }
  const bool portrait = shot_ == Shot::Portrait;
  if (portrait) s.instances.clear(), e.vignette = 0, e.fogDensity = 0, e.sunDir = glm::normalize(glm::vec3(turn < 0 ? .60f : -.60f, -.55f, -.85f)), e.sunColor *= 1.12f, e.skyTint = {.95f, 1.f, 1.12f}, e.iblIntensity = .20f;      // plain daylight, low and from the side they look to, so that brows don't hide the eyes
  const float beat = 1 + .10f * wobble(time_ * 7, 3) + .05f * wobble(time_ * 17, 8);
  // Fire from below behind the teeth, a cold edge from the left and a warm one from the right.
  s.lights.push_back({{0, .5f, -5.6f}, 9.5f, glm::vec3(5.2f, 1.75f, .52f) * 2.6f * beat});
  s.lights.push_back({{-5.2f, .6f, -3.4f}, 7.f, glm::vec3(4.6f, 1.45f, .42f) * 1.3f * beat});
  s.lights.push_back({{5.4f, .6f, -3.2f}, 7.f, glm::vec3(4.6f, 1.45f, .42f) * 1.3f * beat});
  s.lights.push_back({{2.5f, 2.9f, -2.2f}, 6.f, glm::vec3(5.f, 3.3f, 1.9f) * 2.4f});
  s.lights.push_back({{-2.6f, 2.7f, -2.1f}, 6.f, glm::vec3(1.5f, 2.5f, 3.9f) * 2.2f});
  s.lights.push_back({cam.eye + glm::vec3(-1.2f, .9f, 0), 9.f, glm::vec3(.85f, .80f, .75f) * .8f});
  const glm::vec3 own = glm::vec3(.13f, .30f, .48f), foe = glm::vec3(.48f, .11f, .065f), plain = glm::vec3(.10f, .085f, .07f);
  const float apart = kApart * smooth(pairShown_);
  if (pair()) {
    one.emit(c, s.instances, {-apart, kSlab, 0}, own * .28f);
    two.emit(c, s.instances, {kApart + 1.2f * (1 - smooth(pairShown_)), kSlab, 0}, foe * .30f);
    s.lights.push_back({{-3.f, 1.7f, 1.4f}, 4.5f, own * 5.f});
    s.lights.push_back({{3.f, 1.7f, 1.4f}, 4.5f, foe * 5.f});
  } else if (shot_ == Shot::Lobby) {
    for (const Place& p : crew) p.who.emit(c, s.instances, {p.x, kSlab, 0}, p.rim * .28f);
    for (const float x : {-3.2f, -1.1f, 1.1f, 3.2f}) s.lights.push_back({{x, 2.6f, 2.6f}, 5.2f, glm::vec3(1.f, .90f, .78f) * 5.5f * crewShown_});
  } else {
    one.emit(c, s.instances, {-apart, kSlab, 0}, plain);
  }
  if (portrait) {                                // nobody has their picture taken with their eyes shut
    for (Instance& i : s.instances) i.blink = 0;
    return;
  }
  for (const Ember& b : embers_) {
    const float a = smooth(b.age / 1.2f) * smooth((b.life - b.age) / 1.6f) * (.6f + .4f * wobble(time_ * 6, b.life * 40));
    s.particles.push_back({b.pos, b.size, glm::vec4(3.4f, 1.15f, .30f, std::max(0.f, a)), 0, b.vel});
  }
}
}
