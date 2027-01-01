#include "sounds.h"
#include <algorithm>
#include <cmath>
#include <utility>
#include "audio/audio.h"
namespace vor {
namespace {
enum Key : uint64_t { ZoneKey = 1ull << 32, FlyKey = 2ull << 32, RageKey = 3ull << 32, FireKey = 4ull << 32, AirKey = 5ull << 32, MenuKey = 6ull << 32, ChargeKey = 7ull << 32, BeamKey = 8ull << 32, PullKey = 9ull << 32, LieKey = 10ull << 32, GlideKey = 11ull << 32, SongKey = 12ull << 32, PulseKey = 13ull << 32, NoteKey = 14ull << 32, SprintKey = 15ull << 32, StormKey = 16ull << 32, EngineKey = 17ull << 32, MawKey = 18ull << 32, ScoreKey = 19ull << 32, DreadKey = 20ull << 32, MinuteKey = 21ull << 32, PastKey = 22ull << 32, WorksKey = 23ull << 32, LeakKey = 24ull << 32, SwingKey = 25ull << 32, ChainKey = 26ull << 32 };
constexpr int kStage = 1 << 20;             // owner of what is heard while the fighters are shown
constexpr float kWeighs = 16;               // a blow of this much damage is a heavy one
constexpr const char* kLayers[] = {"_calm", "_pulse", "_drive", "_last"};      // of the music
constexpr int kClimb[] = {0, 2, 3, 5, 7, 8, 10, 12, 14, 15, 17, 19};      // half tones: the scale of his music, one note for each second
constexpr float kPeaks = 8;                 // seconds that the music is at its fullest after an ultimate
constexpr float kDire = .3f;                // with less than this share of its health left, a fighter is about to fall
constexpr float kCry = 14;                  // a fighter cries out after this much damage
}
void Sounds::newMatch(const World& w) {
  pain_.assign(w.fighters().size(), 0.f); audio_.reset();
  count_ = -1;
  met_ = struck_ = peak_ = rest_ = 0;
  for (float& l : works_) l = 0;
  stage_.assign(w.fighters().size(), 0);
  level_.assign(w.fighters().size(), 0), rang_.assign(w.fighters().size(), 0);
  root_.assign(w.fighters().size(), 2), heard_.clear();
  survey(w);
  opening_ = w.phase() == Phase::Countdown && w.phaseTime() < 0 && w.round() == 1;
  if (opening_) { Play p; p.placed = false; p.owner = kStage; audio_.cue("match", "opening", p); }
}

void Sounds::flat(const char* cue, const char* what) { Play p; p.placed = false; audio_.cue(cue, what, p); }
void Sounds::event(const World& w, const Event& e, int me, bool heard) {
  const auto& fighters = w.fighters();
  auto known = [&](int id) { return id >= 0 && size_t(id) < fighters.size(); };
  Play flat; flat.placed = false;
  if (e.kind == EventKind::Hunger) { audio_.cue("round", e.pick == 0 ? "closes" : "hunger", flat); return; }
  if (e.kind == EventKind::Knell) { audio_.cue("round", "knell", flat); return; }
  if (e.kind == EventKind::RoundStart) { audio_.cue("round", "start", flat); return; }
  if (e.kind == EventKind::RoundWon) {
    const bool won = e.fighter >= 0 && int(e.amount) == fighters[size_t(me)].team;
    const char* what = w.matchOver() ? "match" : "round";
    if (won && audio_.cue("triumph", w.def(fighters[size_t(me)].self).id, flat)) rest_ = 6, audio_.cue(what, "triumph", flat);      // the fighter's own music ends it
    else audio_.cue(what, e.fighter < 0 ? "draw" : won ? "won" : "lost", flat);
    return;
  }
  if (e.kind == EventKind::ShopOpened) { audio_.cue("shop", "opened", flat); return; }
  if (e.kind == EventKind::ShopClosed) { audio_.cue("shop", "closed", flat); return; }
  if (!known(e.fighter)) return;
  if (e.kind == EventKind::Hit && known(e.other) && (e.other == me || e.fighter == me) && !fighters[size_t(e.other == me ? e.fighter : e.other)].wild()) struck_ = met_ = 1;
  pain_.resize(fighters.size(), 0.f);
  const Fighter& f = fighters[size_t(e.fighter)];
  const CharacterDef& def = w.def(f.def);
  if (e.kind == EventKind::CastStart && e.fighter == me && e.slot == Ult) peak_ = kPeaks;
  // Which of the choices of that key it was; the fighter may have changed its form since.
  const AbilityDef* ability = e.slot < 0 || e.slot >= SlotCount ? nullptr : e.def >= 0 ? &w.def(e.def).ability(e.slot, e.pick) : &w.ability(f, e.slot);
  if (e.kind == EventKind::Death) { audio_.hush(e.fighter); pain_[size_t(e.fighter)] = 0; }     // a reload or shout ends here, seen or not
  if (e.kind == EventKind::Death) fell(w, f);
  if (!heard) return;
  Play p; p.pos = e.pos; p.owner = e.fighter; p.seconds = e.amount;
  switch (e.kind) {
    case EventKind::CastStart: if (ability) audio_.cue("cast", f.castRaged && audio_.has("cast", ability->id + "+rage") ? ability->id + "+rage" : ability->id, p); break;
    case EventKind::EffectFired: p.seconds = 0; if (def.music.exists() && (e.fx.starts_with("reed") || e.fx.ends_with("finale"))) p.pitch = bent(e.fighter); audio_.cue("fire", e.fx, p); break;
    case EventKind::DashStart: p.seconds = 0; p.pitch = 1 + .025f * e.amount; audio_.cue("dash", e.fx, p); break;     // every chained hop a little higher
    case EventKind::DashEnd: p.seconds = 0; audio_.cue("dashend", ability ? ability->id : std::string(), p); break;
    case EventKind::HopMissed: audio_.cue("hopmissed", def.id, p); break;
    case EventKind::EchoStart: audio_.cue("echo", e.fx, p); break;
    case EventKind::WallHit: p.owner = -1; audio_.cue("wall", e.fx, p); break;
    case EventKind::Landed: p.owner = -1; audio_.cue("landed", e.fx, p); break;
    case EventKind::Detonated: p.owner = -1; audio_.cue("boom", e.fx, p); break;
    case EventKind::Reload: if (ability) audio_.cue("reload", ability->id, p); break;
    case EventKind::Purged: audio_.cue("purged", def.id, p); break;
    case EventKind::RageFull: audio_.cue("rage", def.id, p); break;
    case EventKind::RageOver: audio_.cue("calm", def.id, p); break;
    case EventKind::Blinded:
      if (e.other != me) break;
      audio_.deafen(e.amount);
      flat.seconds = e.amount; audio_.cue("blinded", e.fx, flat);
      break;
    case EventKind::Hit: {
      if (!known(e.other)) break;
      p.owner = -1; p.seconds = 0;
      if (e.other == me) p.volume = 1.12f;                        // what hurts me matters more
      audio_.cue("hit", e.fx, p);
      if (fighters[size_t(e.other)].shield > 0) audio_.cue("guarded", {}, p);
      if (e.amount >= kWeighs) audio_.cue("weight", {}, p);         // whatever struck, a heavy blow has a body
      float& pain = pain_[size_t(e.other)];
      pain += e.amount;
      if (pain < (fighters[size_t(e.other)].wild() ? kCry / 4 : kCry) || fighters[size_t(e.other)].health <= 0) break;
      pain = 0;
      p.volume = 1; p.owner = e.other;
      audio_.cue("hurt", w.def(fighters[size_t(e.other)].def).id, p);
      break;
    }
    case EventKind::Broken: p.seconds = 0; audio_.cue("interrupted", def.id, p); break;
    // Things on the ground go by their own names, creatures by theirs.
    case EventKind::Picked: if (ability) p.seconds = 0, audio_.cue("picked", ability->id, p); break;
    case EventKind::Placed:
      if (w.phase() == Phase::Countdown || w.phase() == Phase::Shop) break;                     // the chests of a new round are simply there
      p.owner = -1; p.seconds = 0; audio_.cue("placed", e.fx, p); break;
    case EventKind::Sprung: p.owner = -1; p.seconds = 0; audio_.cue("sprung", e.fx, p); break;
    case EventKind::Ordered: p.owner = -1; p.seconds = 0; audio_.cue("ordered", e.fx, p); break;
    case EventKind::Squares: p.owner = -1; p.seconds = 0; audio_.cue("squares", e.fx, p); break;
    case EventKind::Stepped: p.owner = -1; p.seconds = 0; audio_.cue("stepped", e.fx, p); break;
    case EventKind::Bounced: p.owner = -1; p.seconds = 0; audio_.cue("bounced", e.fx, p); break;
    case EventKind::Ate: if (e.fighter == me) p.seconds = 0, p.pitch = 1 + .16f * std::min(1.f, f.bulk / std::max(1.f, def.coil.most)), audio_.cue("ate", e.amount > 3 ? "big" : "small", p); break;      // nobody else knows what is there
    case EventKind::Turned: p.owner = -1; p.seconds = 0; if (known(e.other)) audio_.cue("turned", w.def(fighters[size_t(e.other)].def).id, p); break;
    case EventKind::Sprinted: if (e.amount > 0) p.seconds = 0, audio_.cue("sprinted", def.id, p); break;
    case EventKind::Struck: p.owner = -1; p.seconds = 0; audio_.cue("struck", e.fx, p); break;
    case EventKind::Reflected: p.owner = -1; p.seconds = 0; audio_.cue("reflected", e.other < 0 ? def.id : e.fx, p); break;
    case EventKind::Charged: p.seconds = 0; audio_.cue(e.amount >= 1 ? "charged" : "charging", ability ? ability->id : std::string(), p); break;
    case EventKind::Rays: p.owner = -1; p.seconds = 0; if (rays_ != e.other) audio_.cue("rays", e.fx, p); rays_ = e.other; break;     // once for all that leave together
    case EventKind::Returned: p.seconds = 0; audio_.cue("returned", def.id, p); break;
    case EventKind::Swallowed: p.owner = -1; p.seconds = 0; audio_.cue("swallowed", e.fx, p); break;
    case EventKind::Gone: if (e.amount == 4) break; p.owner = -1; p.seconds = 0; audio_.cue(e.amount == 3 ? "taken" : e.amount == 2 ? "broken" : "gone", e.fx, p); break;
    case EventKind::Dented: if (Force(e.pick) == Force::Fire) break; p.owner = -1; p.seconds = 0; audio_.cue("battered", e.fx, p); break;
    case EventKind::Smashed: p.owner = -1; p.seconds = 0; audio_.cue("crumbled", "small_" + e.fx, p); break;
    case EventKind::Battered: if (Force(e.pick) == Force::Fire) break; p.owner = -1; p.seconds = 0; audio_.cue("battered", e.fx, p); break;      // fire has a sound of its own
    case EventKind::Crumbled: {
      const Piece& what = w.pieces()[size_t(e.other)];
      p.owner = -1; p.seconds = 0; audio_.cue("crumbled", (what.wall >= 0 && what.shape.tall() ? "" : "small_") + e.fx, p);
      break;
    }
    case EventKind::Summoned: p.seconds = 0; audio_.cue("summoned", def.id, p); break;
    case EventKind::Expired: p.owner = -1; p.seconds = 0; audio_.cue("expired", def.id, p); break;
    case EventKind::Tribute: p.owner = -1; p.seconds = 0; audio_.cue("tribute", def.id, p); break;
    case EventKind::Became: p.seconds = 0; audio_.cue("became", def.id, p); break;
    case EventKind::Aided: p.seconds = 0; audio_.cue("aided", e.fx, p); break;
    case EventKind::ShieldBroke: p.owner = -1; p.seconds = 0; audio_.cue("shieldbroke", {}, p); break;
    case EventKind::Drew: case EventKind::Offered: case EventKind::Drafted:      // nobody else hears him shuffle
      if (e.fighter == me) flat.volume = p.volume, audio_.cue(e.kind == EventKind::Drew ? "drew" : e.kind == EventKind::Offered ? "offered" : "drafted", ability ? ability->id : std::string(), flat);
      break;
    case EventKind::Discarded: p.seconds = 0; audio_.cue("discarded", ability ? ability->id : std::string(), p); break;
    case EventKind::Grown: p.owner = -1; p.seconds = 0; p.pitch = 1 - .06f * (e.amount - 1); audio_.cue("grown", def.id, p); break;     // the higher, the deeper
    case EventKind::Bought: case EventKind::Sold: if (e.fighter == me) audio_.cue("shop", e.kind == EventKind::Bought ? "bought" : "sold", flat); break;
    case EventKind::Earned: if (e.fighter == me && e.amount > 0) audio_.cue("earned", {}, flat); break;
    case EventKind::Fused: if (e.fighter == me) audio_.cue("shop", "fused", flat); break;
    case EventKind::Quested: if (e.fighter == me) audio_.cue("shop", "quest", flat); break;
    case EventKind::Hatched: if (e.other == 0) p.seconds = 0, audio_.cue("hatched", {}, p); break;
    case EventKind::ItemUsed: case EventKind::ItemSprung: p.seconds = 0; audio_.cue("item", e.pick == 1 && w.shop().items[size_t(e.item)].trick.time > 0 ? e.fx + "_after" : e.fx, p); break;      // what comes of it in the end
    case EventKind::Answered: p.seconds = 0; audio_.cue("answered", def.id, p); break;
    case EventKind::Reaped: p.owner = -1; p.seconds = 0; p.volume *= .75f + .25f * std::min(1.f, e.amount / 5); audio_.cue("reaped", e.fx, p); break;     // the more, the louder
    case EventKind::Rolled: p.owner = -1; p.seconds = 0; audio_.cue("rolled", e.fx, p); break;
    case EventKind::Slammed: p.owner = -1; p.seconds = 0; audio_.cue("slammed", e.fx, p); break;
    case EventKind::Rifted: p.seconds = 0; audio_.cue(e.amount > 0 ? "rifted" : "rift", def.id, p); break;
    case EventKind::Alighted: p.seconds = 0; audio_.cue("alighted", def.id, p); break;
    case EventKind::Perched: p.seconds = 0; audio_.cue("perched", def.id, p); break;
    case EventKind::Moved: p.owner = -1; p.seconds = 0; audio_.cue("moved", e.fx, p); break;
    case EventKind::Passed: p.owner = -1; p.seconds = 0; audio_.cue("passed", e.fx, p); break;
    case EventKind::Gathered: p.owner = -1; p.seconds = 0; audio_.cue("gathered", e.fx, p); break;
    case EventKind::Executed: p.owner = -1; audio_.cue("executed", e.fx, p); break;
    case EventKind::Death: p.owner = -1; p.seconds = 0; audio_.cue("death", def.id, p); if (e.other == me && e.fighter != me && !f.wild()) audio_.cue("felled", {}, flat); break;
    case EventKind::Noted:
      if (e.def < 0) break;                               // a blow in time sounds like what it does
      p.seconds = 0;
      if (int(e.amount) < Near) { audio_.cue("sour", def.id, p); break; }
      if (int(e.amount) < Sharp) p.volume *= .8f;
      if (ability) {
        const auto [stop, bend] = Band::closest(audio_, "note", w.def(e.def).ability(e.slot, 0).id, e.item);
        p.volume *= 1 + .06f * float(f.level);            // over a band that grows as well
        p.pitch = bend, audio_.cue(int(e.amount) >= Sharp ? "sharp" : "note", stop, p);
      }
      break;
    case EventKind::Missed: p.seconds = 0; audio_.cue("missed", def.id, p); break;
    case EventKind::Sung: p.seconds = 0; if (e.note == -2) audio_.cue("collapse", def.id, p); else if (e.amount > 0 && e.note == 0) audio_.cue("flawless", def.id, p); break;
    case EventKind::Refitting: if (e.fighter == me) audio_.cue("refitting", def.id, flat); break;       // nobody else is there
    case EventKind::Fitted: if (e.fighter == me) audio_.cue("fitted", def.id, flat); break;
    case EventKind::Seized: audio_.cue("seized", def.id, p); break;
    case EventKind::Cooled: p.seconds = 0; if (e.fighter == me) audio_.cue("cooled", def.id, p); break;
    case EventKind::Inbound: p.owner = -1; p.seconds = 0; audio_.cue("inbound", def.id, p); break;
    case EventKind::Arrived: p.seconds = 0; audio_.cue("arrived", def.id, p); break;
    // A swarm. To fly another one is only heard by whoever does it, and so are their orders.
    case EventKind::Flown: if (e.fighter == me) p.seconds = 0, p.pos = f.pos, audio_.cue("flown", def.id, p); break;
    case EventKind::Fallen: p.owner = -1; p.seconds = 0; if (e.amount <= 0) audio_.cue("fallen", def.id, p); break;
    case EventKind::Emerged: p.owner = -1; p.seconds = 0; audio_.cue("emerged", w.def(f.self).id, p); break;
    case EventKind::Slipped: audio_.cue(e.fighter == me ? "slipped" : "clouded", def.id, p); break;
    case EventKind::SlipOver: p.seconds = 0; audio_.cue("slipover", def.id, p); break;
    case EventKind::Startled:                             // only the two of them know
      if (e.other != me && e.fighter != me) break;
      p.owner = -1, p.seconds = 0, audio_.cue("startled", def.id, p);
      break;
    case EventKind::Afflicted:                            // each eye that opens is a little higher than the last
      if (known(e.other) && (e.other == me || e.fighter == me) && def.clock.exists() && w.lasting(def.clock.index).id == e.fx) {      // the seconds on somebody climb a scale, and the twelfth is above it
        p.owner = -1, p.seconds = 0, p.pos = fighters[size_t(e.other)].pos, p.pitch = std::exp2(float(kClimb[std::clamp(int(e.amount) - 1, 0, 11)] - 10) / 12), audio_.cue("counted", def.id, p);
        break;
      }
      if (!known(e.other) || (e.other != me && e.fighter != me) || def.swarm.dreadIndex < 0 || w.lasting(def.swarm.dreadIndex).id != e.fx) break;
      p.owner = -1, p.seconds = 0, p.pos = fighters[size_t(e.other)].pos;
      if (int(e.amount) >= w.lasting(def.swarm.dreadIndex).most) { audio_.cue("dreaded", def.id, p); break; }
      p.pitch = .84f + .045f * e.amount, audio_.cue("dread", def.id, p);
      break;
    case EventKind::Posted: if (e.fighter == me) flat.pitch = 1 + .06f * float(e.pick), audio_.cue("posted", def.id, flat); break;
    case EventKind::Unrolled: if (e.fighter == me) audio_.cue("unrolled", def.id, flat); break;
    case EventKind::Recalled: if (e.fighter == me) audio_.cue("recalled", def.id, flat); break;
    // Time. Whoever is thrown ahead can be anybody, the rest is what somebody with a clock does.
    case EventKind::Skipped: p.owner = -1; p.seconds = 0; audio_.cue("skipped", {}, p); break;
    case EventKind::Rejoined: p.seconds = 0; audio_.cue("rejoined", {}, p); break;
    case EventKind::Parted: p.seconds = 0; audio_.cue("parted", def.id, p); break;
    case EventKind::Chosen: p.owner = -1; p.seconds = 0; audio_.cue("chosen", def.id, p); break;
    case EventKind::Lent: p.owner = -1; p.seconds = 0; audio_.cue("lent", def.id, p); break;
    case EventKind::Left: p.owner = -1; p.seconds = 0; audio_.cue("left", def.id, p); break;
    case EventKind::Retracing: if (e.fighter == me) audio_.cue("retracing", def.id, flat); break;
    case EventKind::Lapsed: if (e.fighter == me) audio_.cue("lapsed", def.id, flat); break;
    case EventKind::Repaid: if (e.fighter == me) audio_.cue("repaid", def.id, flat); break;
    case EventKind::Rehearsing: p.owner = -1; p.seconds = 0; audio_.cue("rehearsing", def.id, p); break;
    case EventKind::Enacted: p.owner = -1; p.seconds = 0; audio_.cue("enacted", def.id, p); break;
    case EventKind::Stilled: p.owner = -1; p.seconds = 0; audio_.cue("stilled", def.id, p); break;
    case EventKind::Caught: p.owner = -1; p.seconds = 0; audio_.cue("stuck", {}, p); break;
    case EventKind::Stirred: p.owner = -1; p.seconds = 0; audio_.cue("stirred", def.id, p); break;
    case EventKind::Opened: p.owner = -1; p.seconds = 0; audio_.cue("opened", def.id, p); break;
    case EventKind::Shut: p.owner = -1; p.seconds = 0; audio_.cue("shut", def.id, p); break;
    case EventKind::Crossed: p.seconds = 0; audio_.cue("crossed", def.id, p); break;
    case EventKind::Rewritten: audio_.cue("rewritten", def.id, flat); break;        // everybody notices that
    // Fighter is who has looked for the first three of these, so the cue belongs to whoever it has looked at.
    case EventKind::Maddened: if (known(e.other)) p.owner = -1, p.seconds = 0, audio_.cue(e.pick >= 2 ? "second_act" : "first_act", w.def(fighters[size_t(e.other)].self).id, e.fighter == me ? flat : p); break;
    case EventKind::Entranced: if (known(e.other)) p.owner = -1, p.seconds = 0, audio_.cue("unmasked", w.def(fighters[size_t(e.other)].self).id, e.fighter == me ? flat : p); break;
    case EventKind::Scripting: if (e.fighter == me) audio_.cue("scripting", def.id, flat); break;
    case EventKind::Shelved: if (e.fighter == me) audio_.cue("shelved", def.id, flat); break;
    case EventKind::Scripted: if (e.fighter == me || e.other == me) audio_.cue("scripted", def.id, flat); else p.owner = -1, p.seconds = 0, audio_.cue("scripted", def.id, p); break;
    case EventKind::OffScript: p.owner = -1, p.seconds = 0, audio_.cue("offscript", def.id, p); break;
    case EventKind::Beheld: p.owner = -1, p.seconds = 0, audio_.cue("beheld", def.id, p); break;
    // A clapper on a chain: the harder it rings, the louder and the lower.
    case EventKind::Clanged: {
      const float heavy = std::min(1.f, e.amount / std::max(1.f, def.bell.full));
      p.owner = -1, p.seconds = 0, p.volume *= .25f + .85f * heavy, p.pitch = 1.14f - .16f * heavy, audio_.cue("clanged", e.fx, p);
      break;
    }
    case EventKind::Moored: p.owner = -1, p.seconds = 0, audio_.cue("moored", def.id, p); break;
    case EventKind::Launched: p.seconds = 0, p.volume *= .6f + .4f * std::min(1.f, e.amount / 14), audio_.cue("launched", def.id, p); break;
    case EventKind::Tolled: p.owner = -1, p.seconds = 0, p.pitch = 1 + .06f * std::min(e.amount - 1, 6.f), audio_.cue("tolled", def.id, p); break;      // every stroke a little higher
    case EventKind::TollOver: p.seconds = 0, audio_.cue(e.pick == 1 ? "tollbroken" : "tollover", def.id, p); break;
    case EventKind::Respawn: audio_.cue("respawn", def.id, p); break;
    default: break;
  }
}

void Sounds::menu(const char* what) { Play flat; flat.placed = false; if (what) audio_.cue("menu", what, flat); }
void Sounds::cue(const char* cue, const char* what, glm::vec2 pos) { Play p; p.pos = pos; audio_.cue(cue, what, p); }
void Sounds::struck(bool head) { Play flat; flat.placed = false; audio_.cue("marker", head ? "head" : "body", flat); }
void Sounds::refused(const char* why) { Play flat; flat.placed = false; audio_.cue("refused", why, flat); }
void Sounds::menuFrame(float dt, const std::string& whose, bool grand, bool audible) {
  constexpr float kDwells = .45f;             // seconds that a fighter is looked at before its music is fetched
  dwelt_ = whose == chosen_ ? dwelt_ + dt : 0, chosen_ = whose;
  if (whose.empty() || dwelt_ >= kDwells || pieces_.empty()) wants_ = !whose.empty() && (audio_.has("theme", whose + "_menu") || audio_.has("theme", whose + "_calm")) ? whose : "menu";
  if (audible) play(wants_, {1, grand ? 1.f : 0.f, grand && wants_ != "menu" ? .8f : 0.f, 0}, dt, 1.1f, 1.1f, true);
  else pieces_.clear();
  Play flat; flat.placed = false;
  drone_ = std::clamp(drone_ + (audible ? -dt : dt) / 2, 0.f, 1.f), flat.volume = drone_;      // without music the menus are not quite silent
  if (drone_ > 0) audio_.hold(MenuKey, "ambience", "menu", flat);
  audio_.update(dt);
}
void Sounds::step(const World& w, int fighter, glm::vec2 pos, bool heard) {
  if (!heard) return;
  Play p; p.pos = pos;
  audio_.cue("step", w.def(w.fighters()[size_t(fighter)].def).id, p);
  ground(w.fighters()[size_t(fighter)], pos);
}

void Sounds::begin(glm::vec2 ear, glm::vec2 right) { audio_.ear(ear, right); rays_ = -1; }
void Sounds::pulling(const World& w, const Thing& t) {
  Play p; p.pos = t.pos;
  audio_.hold(PullKey | uint32_t(t.id), "pull", w.kind(t).id, p);
}
void Sounds::lying(const World& w, const Thing& t) {
  if (!audio_.has("lies", w.kind(t).id)) return;
  Play p; p.pos = t.pos; p.volume = std::clamp((w.kind(t).life - t.age) / .8f, 0.f, 1.f);
  audio_.hold(LieKey | uint32_t(t.id), "lies", w.kind(t).id, p);
}
void Sounds::zone(const Zone& z) {
  Play p; p.pos = z.pos; p.volume = std::clamp((z.life - z.age) / .8f, 0.f, 1.f);
  audio_.hold(ZoneKey | uint32_t(z.id), "zone", z.effect.fx, p);
}
void Sounds::flying(int id, glm::vec2 pos, const std::string& fx) {
  if (!audio_.has("fly", fx)) return;
  Play p; p.pos = pos;
  audio_.hold(FlyKey | uint32_t(id), "fly", fx, p);
}
void Sounds::fighter(const World& w, const Fighter& f) {
  if (f.act == Act::Dead) return;
  Play p; p.pos = f.pos;
  if (w.def(f.def).flat && (f.bay == Bay::Out || f.id != me_)) {      // from the sky it is only faint
    Play hum = p; hum.volume = f.bay == Bay::Choosing || f.bay == Bay::Placing ? .35f : .55f + .45f * std::min(1.f, glm::length(f.vel) / std::max(.1f, w.def(f.def).speed));
    audio_.hold(EngineKey | uint32_t(f.id), "engine", w.def(f.def).id, hum);
  }
  if (w.def(f.self).wings && !w.def(f.self).flat && f.bay == Bay::Out) {          // wings: each has a voice of its own, and all of them get higher in the frenzy
    Play buzz = p; buzz.volume = (f.fly ? .5f : .7f) + .3f * std::min(1.f, glm::length(f.vel) / std::max(.1f, w.def(f.def).speed)), buzz.pitch = (.84f + .05f * float(f.id % 5) + .13f * std::min(1.f, glm::length(f.vel) / std::max(.1f, w.def(f.def).speed))) * (w.raving(f) ? 1.22f : 1);
    audio_.hold(EngineKey | uint32_t(f.id), "engine", w.def(f.fly && f.owner >= 0 ? w.fighters()[size_t(f.owner)].self : f.self).id, buzz);
  }
  if (const int eyes = f.id == me_ ? w.dread(f) : 0; eyes > 2) {      // its own heart, louder and faster the more eyes there are
    Play heart; heart.placed = false, heart.volume = .25f + .075f * float(eyes), heart.pitch = .86f + .034f * float(eyes);
    for (const Status& s : f.lasting) if (s.by >= 0 && w.def(w.fighters()[size_t(s.by)].self).swarm.dreadIndex == s.kind) { audio_.hold(DreadKey | uint32_t(f.id), "dreading", w.def(w.fighters()[size_t(s.by)].self).id, heart); break; }
  }
  if (f.gliding()) audio_.hold(GlideKey | uint32_t(f.id), "gliding", w.def(f.def).id, p);
  if (f.storm > 0) audio_.hold(StormKey | uint32_t(f.id), "storming", w.def(f.def).id, p);
  if (f.sprinting) audio_.hold(SprintKey | uint32_t(f.id), "sprinting", w.def(f.def).id, p);
  if (f.charging > 0 && f.chargeSlot >= 0) audio_.hold(ChargeKey | uint32_t(f.id), "holding", w.ability(f, f.chargeSlot).id, p);
  if (const std::optional<Effect> e = w.beam(f)) audio_.hold(BeamKey | uint32_t(f.id), "beam", e->fx, p);
  if (w.def(f.def).music.exists()) music(w, f);
  if (w.def(f.def).bell.exists()) {       // what its speed sounds like: this is how to hear a full swing without looking at it
    const float speed = glm::length(f.bobVel), m = std::min(1.3f, w.momentum(f));
    Play swing = p; swing.pos = f.clapper == Clapper::Moored ? f.pos : f.bob;
    if (m > .2f && f.clapper != Clapper::Sinking) swing.volume = m * m, swing.pitch = .62f + .62f * m, audio_.hold(SwingKey | uint32_t(f.id), "swinging", w.def(f.def).id, swing);
    if (f.clapper == Clapper::Home || f.clapper == Clapper::Moored || (f.clapper == Clapper::Held && speed > 1 && m < .45f)) {      // dragged over the ground, or hauled in
      swing.volume = f.clapper == Clapper::Held ? .45f * std::min(1.f, speed / 4) : .9f, swing.pitch = f.clapper == Clapper::Held ? .9f : 1.15f;
      audio_.hold(ChainKey | uint32_t(f.id), "chained", w.def(f.def).id, swing);
    }
  }
  if (f.still > 0) { Play glass = p; glass.volume = std::min(1.f, f.still / .6f), audio_.hold(MinuteKey | uint32_t(f.id), "minute", w.def(f.self).id, glass); }
  if (!f.enraged) return;
  audio_.hold(RageKey | uint32_t(f.id), "raging", w.def(f.def).id, p);
}
// His music goes on for as long as the round does: a theme of his own between the songs, with a blow of the whole band on every beat, which is when he
// should strike, and the music of the song while he plays one. Both are heard where the picture shows them.
bool Sounds::compose(const std::string& name, const SongDef::Piece& piece, int verse, int beat, int level, int hand, bool swells) {
  if (!audio_.composed(name)) audio_.compose(name, band_.score(piece, verse, beat, level, hand, swells));
  return true;
}
float Sounds::bent(int fighter) const {
  if (size_t(fighter) >= root_.size()) return 1;
  const int up = (root_[size_t(fighter)] - 2 + 17) % 12 - 5;       // they were recorded in D
  return std::pow(2.f, float(up) / 12);
}
void Sounds::music(const World& w, const Fighter& f) {
  const CharacterDef& d = w.def(f.def);
  if (stage_.size() < w.fighters().size()) stage_.resize(w.fighters().size(), 0), level_.resize(w.fighters().size(), 0), rang_.resize(w.fighters().size(), 0), root_.resize(w.fighters().size(), 2);
  const int stage = d.music.stage(f.run), before = std::exchange(stage_[size_t(f.id)], stage), was = std::exchange(level_[size_t(f.id)], int(f.level));
  if (w.phase() != Phase::Fighting) return;
  pulse_ = true;
  Play p; p.pos = f.pos; p.owner = f.id;
  const bool rings = f.playing() && f.songChord;
  if (!std::exchange(rang_[size_t(f.id)], uint8_t(rings)) && rings) { Play all = p; all.volume = .35f + .65f * std::min(1.f, w.earned(f)); audio_.cue("chord", d.id, all); }      // under whatever this song ends with
  if (f.level > was && w.again(f)) audio_.cue("encore", d.id, p);
  else if (const int up = std::max(stage > before ? stage : 0, f.level > was ? 1 + int(f.level) / 3 : 0); up > 0) audio_.cue("stage", d.id + "_" + std::to_string(std::min(up, 3)), p);
  if (f.playing() && f.bellows < .95f) {
    Play air = p; air.volume = (1 - f.bellows) * (1 - f.bellows) * (f.id == me_ ? 1.f : .4f);
    audio_.hold(LeakKey | uint32_t(f.id), "leak", d.id, air);
  }
  if (f.id != me_) p.volume = f.playing() ? .6f : .4f;       // somebody else's beat is only a warning
  const uint32_t who = uint32_t(f.id) << 24;
  const float at = float(f.songAt) + ahead_;
  const auto name = [](const std::string& piece, int verse, int beat, int level, int hand) { return piece + "-" + std::to_string(verse) + "-" + std::to_string(beat) + "-" + std::to_string(level) + "-" + std::to_string(hand); };
  if (f.playing()) {
    const SongDef::Piece& piece = w.piece(f);
    const std::string& song = d.ability(f.songSlot, f.songPick).id;
    for (uint32_t k = 0; k < 3; ++k) if (f.sustained[k] > 0) {
      const auto [stop, bend] = Band::closest(audio_, "sustain", song, w.sheet(f).notes[size_t(f.sustained[k] - 1)].tone);
      Play held = p; held.pitch = bend;
      audio_.hold(NoteKey | uint64_t(who) | k << 6 | f.sustained[k], "sustain", stop, held);
    }
    // The part before goes on until the first beat of the new one.
    const int part = at >= 0 ? f.songPart : f.songPart - 1, beat = at >= 0 ? f.songBeat : w.beat(f), most = band_.levels(piece.band);
    const int next = f.songPart + 1, level = std::min(most, int(f.level)), hand = f.touch;
    compose(song + piece.id + name("", piece.part(f.songPart), f.songBeat, level, hand), piece, piece.part(f.songPart), f.songBeat, level, hand);
    if (size_t(next) < piece.parts.size() || w.applauded(f)) for (const int l : {int(f.level) + 1, int(f.level)}) {      // so that it is ready when it comes
      if (size_t(l) >= d.music.levels.size()) continue;
      const int pace = d.music.speeds[f.speed].beats[size_t(l)];
      compose(song + piece.id + name("", piece.part(next), pace, std::min(most, l), hand), piece, piece.part(next), pace, std::min(most, l), hand);
    }
    if (part >= 0) {
      const int verse = piece.part(part), then = at >= 0 ? level : std::min(most, was);
      const SongDef::Verse& v = piece.verses[size_t(verse)];
      const float into = at >= 0 ? at : at + float(v.beats * beat);
      if (const size_t b = size_t(std::max(0.f, into) / float(beat)); b < v.chords.size()) root_[size_t(f.id)] = v.chords[b].root;
      if (at >= 0) heard_[f.id] = song + piece.id + name("", verse, beat, then, hand);
      audio_.follow(SongKey | uint64_t(who) | uint32_t(part & 63) << 12 | uint32_t(beat), "score", heard_[f.id], p, double(into) * World::kStep);
      return;
    }
  }
  // Between the songs.
  const SongDef::Piece& theme = band_.between();
  if (theme.parts.empty()) return;
  const int beat = w.beat(f), length = theme.verses.front().beats * beat;
  const float now = float(f.pulse) + ahead_;
  const int section = int(now / float(length)), verse = theme.part(section % int(theme.parts.size())), shown = f.playing() ? 0 : stage;
  const int every = d.music.swell.every;
  const auto swells = [&](int n) { return every > 0 && (n + 1) * theme.verses.front().beats % every == 0; };      // its last beats are those in which he should strike
  const auto play = [&](int n) { return "theme" + name("", theme.part(n % int(theme.parts.size())), beat, shown, -1) + (swells(n) ? "+" : ""); };
  compose(play(section), theme, verse, beat, shown, -1, swells(section));
  if (now - float(section * length) > float(length) / 2) compose(play(section + 1), theme, theme.part((section + 1) % int(theme.parts.size())), beat, shown, -1, swells(section + 1));
  if (const size_t b = size_t((now - float(section * length)) / float(beat)); b < theme.verses[size_t(verse)].chords.size()) root_[size_t(f.id)] = theme.verses[size_t(verse)].chords[b].root;
  audio_.follow(PulseKey | uint64_t(who) | uint32_t(section & 255) << 12 | uint32_t(shown) << 8 | uint32_t(beat), "score", play(section), p, double(now - float(section * length)) * World::kStep);
}
void Sounds::meets(const World& w, const Fighter& f) {
  constexpr float kClose = 15;                 // metres: further away it is only somebody in the distance
  if (w.phase() == Phase::Fighting && glm::distance(f.pos, w.fighters()[size_t(me_)].pos) < kClose) met_ = 1;
}
std::string Sounds::pieceOf(const std::string& id) const { return audio_.has("theme", id + "_calm") ? id : "fight"; }
void Sounds::play(const std::string& name, std::array<float, 4> want, float dt, float grows, float fades, bool menu) {
  constexpr float kMenu = .8f, kAlone = .5f;  // how much louder music is in the menus, and its quiet part while that is all there is: this share on top
  if (std::none_of(pieces_.begin(), pieces_.end(), [&](const Tune& p) { return p.name == name; })) {
    Tune piece{name, nextPiece_++ & 0xffff};
    if (audio_.has("theme", name + "_calm")) for (size_t i = 0; i < 4; ++i) piece.cues[i] = name + kLayers[i];
    else piece.cues[0] = name + "_menu";                                  // one recording for all of it, instead of layers
    pieces_.push_back(std::move(piece));
  }
  for (Tune& piece : pieces_) {
    const bool on = piece.name == name;
    const bool heard = piece.sounds(), alone = piece.cues[1].empty();
    bool there = true;
    for (size_t i = 0; i < 4 && on && !heard; ++i) if (want[i] > 0 && !piece.cues[i].empty()) there &= audio_.ready("theme", piece.cues[i]);
    if (!heard) piece.gain = menu;
    else piece.gain = std::clamp(piece.gain + (menu ? dt : -dt), 0.f, 1.f);
    if (!there) continue;                                                 // all begin together, once all of them have been read
    for (size_t i = 0; i < 4; ++i) {
      if (piece.cues[i].empty()) continue;
      const float to = on ? want[i] : 0;
      float& l = piece.loud[i];
      l = to > l ? std::min(to, l + dt / grows) : std::max(to, l - dt / fades);
      if (l <= 0) continue;
      Play p; p.placed = false; p.volume = l * l * (3 - 2 * l) * (1 + kMenu * piece.gain) * (i == 0 && !alone ? 1 + kAlone * (1 - piece.loud[1]) * (1 - piece.gain) : 1);
      audio_.follow(ScoreKey | piece.key << 2 | i, "theme", piece.cues[i], p, piece.at);
    }
    if (piece.sounds()) piece.at += double(dt);
  }
  std::erase_if(pieces_, [&](const Tune& p) { return p.name != name && !p.sounds(); });
}
void Sounds::score(const World& w, float dt) {
  constexpr float kMeets = 7, kStrikes = 9, kGrows = 1.4f, kFades = 4;      // seconds: how long a meeting and a blow go on in the music, and how fast it comes and goes
  met_ = std::max(0.f, met_ - dt / kMeets), struck_ = std::max(0.f, struck_ - dt / kStrikes);
  peak_ = std::max(0.f, peak_ - dt), rest_ = std::max(0.f, rest_ - dt);
  const Fighter& own = w.fighters()[size_t(me_)];
  const bool on = w.phase() == Phase::Fighting && own.act != Act::Dead, last = w.roundsToWin() > 0 && w.deciding(), silent = w.matchOver() || pulse_ || opening_ || rest_ > 0;
  const float quiet = silent ? 0.f : inThePast(w) ? .25f : 1.f, meets = on && met_ > 0 ? 1.f : 0.f, strikes = on && struck_ > 0 ? 1.f : 0.f, peak = on && peak_ > 0 ? 1.f : 0.f;
  const float dire = own.health < kDire * w.most(own) ? .8f * strikes : 0.f;
  const std::string &id = w.def(own.self).id, piece = pieceOf(id);
  for (const char* layer : kLayers) audio_.ready("theme", piece + layer);      // so that each is there when it is needed
  audio_.ready("triumph", id);
  play(piece, {quiet * (w.phase() == Phase::Shop ? .85f : 1), quiet * std::max({meets, peak, on && last ? .45f : 0.f}), quiet * std::max(strikes, peak), quiet * std::max({peak, dire, on && last ? .55f + .45f * meets : 0.f})},
       dt, peak > 0 ? .35f : kGrows, silent ? .8f : kFades);
  pulse_ = false;
  works(w, dt);
}
bool Sounds::inThePast(const World& w) const { return w.window().open && w.window().inside && w.window().owner == me_; }
// Clockwork that joins in with the music of the fight, more of it the closer an opponent is to its twelfth second: that is when to go on shooting.
void Sounds::works(const World& w, float dt) {
  const Fighter& own = w.fighters()[size_t(me_)];
  const ClockDef& c = w.def(own.self).clock;
  int most = 0;
  if (c.exists() && w.phase() == Phase::Fighting && own.act != Act::Dead)
    for (const Fighter& f : w.fighters()) if (f.team != own.team && f.act != Act::Dead && !f.lasting.empty()) most = std::max(most, w.stacks(f, c.index));
  const auto tune = std::find_if(pieces_.begin(), pieces_.end(), [&](const Tune& p) { return p.name == pieceOf(w.def(own.self).id); });      // it keeps time with that
  const double at = tune == pieces_.end() ? 0. : tune->at;
  constexpr const char* kWorks[] = {"run", "race", "burst"};
  constexpr int kFrom[] = {2, 5, 9};
  Play p; p.placed = false;
  for (uint32_t i = 0; i < 3; ++i) {
    float& l = works_[i];
    l = most >= kFrom[i] ? std::min(1.f, l + dt / .12f) : std::max(0.f, l - dt / .9f);
    p.volume = l;
    if (l > 0) audio_.follow(WorksKey | i, "works", kWorks[i], p, at);
  }
}
void Sounds::end(const World& w, float dt) {
  score(w, dt);
  Play flat; flat.placed = false;
  audio_.hold(AirKey, "ambience", w.arena().name, flat);
  if (inThePast(w)) audio_.hold(PastKey, "pastime", w.def(w.fighters()[size_t(me_)].self).id, flat);
  if (opening_ && w.phaseTime() >= 0) opening_ = false, audio_.hush(kStage, .5f);          // it may have been skipped
  const Fighter& own = w.fighters()[size_t(me_)];
  if (w.phase() == Phase::Fighting && w.shrinks() && own.act != Act::Dead) {               // the edge can be heard gnawing, from where it is closest
    const World::Ring& now = w.safe();
    const glm::vec2 out = own.pos - now.pos;
    const float far = glm::length(out);
    if (w.bitten(own)) {
      flat.volume = .8f, audio_.hold(MawKey, "hunger", "gnaws", flat), flat.volume = 1;
      if ((gnawed_ -= dt) <= 0) gnawed_ = .9f, audio_.cue("hunger", "bites", flat);
    } else {
      gnawed_ = 0;
      Play p; p.pos = far > .01f ? now.pos + out / far * now.radius : own.pos + glm::vec2(now.radius, 0);
      audio_.hold(MawKey, "hunger", "gnaws", p);
    }
  }
  const float left = w.closedIn();
  const bool counts = w.phase() == Phase::Countdown && w.phaseTime() >= 0, late = w.phase() == Phase::Fighting && w.shrinks() && left > 0 && left <= 5;
  const int now = counts ? int(w.phaseTime() / World::kCountdown * 3) : late ? 10 + int(left) : -1;
  if (now >= 0 && now != count_) audio_.cue("round", counts ? "count" : "clock", flat);
  count_ = now;
  uint32_t n = 0;
  for (const LightDef& l : w.arena().lights) {
    ++n;
    if (!isFire(l) || !w.burns(l)) continue;
    Play p; p.pos = {l.pos.x, l.pos.z}; p.pitch = 1 + .04f * float(n % 5) - .08f;       // no two fires alike
    audio_.hold(FireKey | n, "brazier", {}, p);
  }
  audio_.update(dt);
}
}
