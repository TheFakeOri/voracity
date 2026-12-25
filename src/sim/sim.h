#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include <glm/glm.hpp>
namespace vor {
// Units: metres, seconds, radians. slow is a fraction (0.3 = 30% slower). knockback is the initial push speed in m/s,
// which dies out quickly (distance is about knockback / 9). JSON files give angles in degrees.
// Abilities are data: a list of effects run on a timeline. New characters need only a new JSON file.
enum class EffectKind : uint8_t { MeleeCone, Projectile, Dash, AreaBurst, Lob, SwapWeapon };
struct Effect {
  EffectKind kind{}; float at = 0;             // seconds after the cast starts
  float damage = 0, knockback = 0, stun = 0, slow = 0, slowTime = 0;
  float range = 0, radius = 0, halfAngle = 0;  // MeleeCone: range+halfAngle. AreaBurst: radius at range towards aim (0 = on self)
  float speed = 0, duration = 0;               // Projectile: speed, range, radius. Dash: range over duration
  bool pierce = false, invulnerable = false, hitOnPass = false; // Dash flags; hitOnPass uses damage/radius
  std::string fx;                              // visual id for the app
  float spread = 0, moveSpread = 0;            // Projectile: random error to either side, and how much running adds
  // Lob: thrown over low cover to the aimed point (range, speed), stopped by tall walls. It goes off `fuse` seconds after landing:
  // damage, knockback, stun, slow and blind within radius, then fire on the ground for `burn` seconds.
  float fuse = 0, blind = 0, burn = 0, burnDamage = 0;  // burnDamage per second; blind is the longest it lasts, less when far off or looking away
  int shots = 0;                               // SwapWeapon: shots with the other weapon, 0 = back to the first one
  std::string model;                           // Lob: what flies
  int count = 1; float fan = 0;                // Projectile: this many at once, spread evenly over `fan`
  float bleed = 0, bleedTime = 0;              // damage per second for bleedTime seconds; up to kMostBleeds hits add up and each renews the time
  float execute = 0;                           // a victim left with this share of its health or less dies
  bool toAim = false;                          // Dash: ends at the aimed point if that is closer than range
  float echo = 0;                              // Dash with hitOnPass: this long after it ends a shadow repeats it along the same path
  float purge = 0;                             // share of the caster's own delayed damage (see GritDef) that is wiped away
};
// Leaping again just as the feet touch the ground chains hops, each faster than the last.
struct HopDef { float window = 0, gain = 0; int max = 0; std::string clip, land; };  // window: seconds before and after landing; gain: speed added per hop
struct AbilityDef { std::string id, name, clip, fx; float cooldown = 1, castTime = 0, recover = 0, moveScale = 1; std::vector<Effect> effects;
  bool track = false;                          // the aim follows the mouse during the cast
  float warmup = 0;                            // cooldown at the start of a round
  HopDef hop{}; std::string icon{};             // hop: for a dash
  std::vector<Effect> raged{};                  // replaces `effects` for casts that start at full rage; empty = no difference
  bool needsRage = false;                       // only works at full rage
  int shells = 0; float reload = 0;             // Attack: shots before a reload of that many seconds, 0 = never reloads
  bool exists() const { return !effects.empty(); }
  const std::vector<Effect>& list(bool enraged) const { return enraged && !raged.empty() ? raged : effects; } };
// The first six are pressed by the player; every kit has Attack, Skill and Dash, the others are optional.
// AltAttack replaces Attack while the other weapon is out, SwapBack puts that weapon away after its last shot.
enum Slot { Attack = 0, Skill = 1, Dash = 2, Skill2 = 3, Skill3 = 4, Ult = 5, AltAttack = 6, SwapBack = 7, SlotCount = 8 };
constexpr int kInputSlots = 6;
struct SwapDef { std::string name, clipPrefix; float speed = 1; };  // the other weapon: clips with this prefix replace the normal ones; speed: share of the run speed
// Rage fills with damage dealt. Once full it lasts `lasts` seconds and drains, longer while hits keep landing.
struct RageDef { float full = 0;               // damage that fills it, 0 = this character has no rage
  float calm = 4, decay = .1f;                 // a meter that isn't full yet: seconds without dealing damage before it drops, and how much per second
  float lasts = 8, refill = .3f;               // at full rage: seconds, and how much hits still count towards the meter
  float speed = 1, reload = 1;                 // at full rage: factor on the run speed, and how many times faster reloading is
  std::string clipPrefix, meter;               // clips with this prefix replace the normal ones; meter: pictures for the HUD
  bool exists() const { return full > 0; } };
struct GritDef { float share = 0, time = 0; };  // this share of the damage taken arrives late, spread over `time` seconds
struct CharacterDef { std::string id, name, model; float modelScale = 1, modelYaw = 0, health = 100, speed = 5, radius = .45f;
  glm::vec3 color{1}; AbilityDef abilities[SlotCount]; SwapDef swap; RageDef rage; GritDef grit;
  std::vector<std::pair<std::string,std::string>> clips; };  // role (idle, run, hit, death...) -> clip name in the model
struct Wall { glm::vec2 center{0}, half{1}; float angle = 0; bool circle = false; bool low = false;  // circle: radius = half.x; low: blocks movement, not projectiles
  float height = 2.5f, core = 1;               // metres; core: share of `half` that is as tall as `height` (a pillar is thinner than its plinth)
  static constexpr float kTall = 1.8f;         // from here on it hides a standing fighter
  bool tall() const { return height >= kTall; } };
struct PropDef { std::string model; glm::vec3 pos{0}; float yaw = 0; glm::vec3 scale{1}; };
struct LightDef { glm::vec3 pos{0}, color{1}; float radius = 6; bool flicker = false; };
struct ArenaDef { std::string name, environment; glm::vec2 half{14,10}; std::vector<Wall> walls; std::vector<PropDef> props;
  std::vector<LightDef> lights; std::vector<glm::vec2> spawns; };  // spawn 0 = player, 1 = opponent
bool loadCharacter(const std::string& path, CharacterDef&, std::string& error);
bool loadArena(const std::string& path, ArenaDef&, std::string& error);

struct Input { glm::vec2 move{0}; glm::vec2 aim{0,1}; bool hold[SlotCount]{}; };  // aim = world point under the mouse
enum class Brain : uint8_t { Human, Dummy, Bot };       // Dummy stands and respawns; Bot moves, dodges and fights
enum class Act : uint8_t { Idle, Run, Cast, Hit, Dead };
struct Fighter { int id = 0; int def = 0; int team = 0; Brain brain{}; glm::vec2 pos{0}, vel{0}, knock{0}; float facing = 0;
  float health = 0, stunned = 0, slowed = 0, slowAmount = 0, invulnerable = 0; Act act = Act::Idle; float actTime = 0;
  int castSlot = -1; float castTime = 0; glm::vec2 castDir{0,1}; bool dashing = false;
  float cooldown[SlotCount]{}; float respawn = 0; glm::vec2 home{0};
  glm::vec2 castPoint{0};     // world point aimed at by the current cast, fixed at its start: where a ranged AreaBurst or a Lob lands
  float blinded = 0, blindFor = 0;            // seconds left, and how long this blindness was at first
  bool swapped = false; int shots = 0;        // the other weapon is out, shots left in it
  int hops = 0; float air = 0; bool hopMissed = false;    // chained hops so far, seconds until the feet touch the ground, pressed too early
  float rage = 0; bool enraged = false, castRaged = false; // rage 0..1; enraged from the moment it is full until it is empty; castRaged: the current cast started enraged
  int shells = 0; float reload = 0, reloadFor = 0;         // shots left in the gun; seconds until it is loaded again, 0 = not reloading, and how long that takes in all
  float wound = 0;                                         // delayed damage still to come
  int bleeds = 0; float bleed = 0; };                      // bleeding wounds and seconds until they close
struct Projectile { int id = 0, owner = 0, team = 0; glm::vec2 pos{0}, vel{0}; float radius = .2f, travelled = 0; Effect effect;
  uint64_t hitMask = 0; int slot = -1; };  // fighters already hit, one bit per id
struct Lob { int id = 0, owner = 0, team = 0, slot = -1; glm::vec2 from{0}, to{0}; float time = 0, flight = 0; Effect effect;  // goes off at flight + effect.fuse
  bool landed() const { return time >= flight; }
  glm::vec2 pos() const { return landed() || flight <= 0 ? to : from + (to - from) * (time / flight); } };
struct Echo { int id = 0, owner = 0, team = 0, slot = -1; glm::vec2 from{0}, to{0}; float time = 0, duration = .2f, radius = .5f; Effect effect; uint64_t hitMask = 0;  // the shadow of a dash; time < 0 = still to come
  float along() const { return duration <= 0 ? 1.f : glm::clamp(time / duration, 0.f, 1.f); } glm::vec2 pos() const { return from + (to - from) * along(); } };
struct Zone { int id = 0, owner = 0, team = 0, slot = -1; glm::vec2 pos{0}; float radius = 1, age = 0, life = 1, next = 0; Effect effect; };  // burning ground
// Fighter::id is its index in World::fighters(). castTime counts up from the start of the cast; cooldown[] counts down.
// Event fields: `fighter` acts and `other` is acted upon.
//  CastStart   fighter, slot, pos, dir, amount = seconds until the first effect, fx = ability fx (area marker: Fighter::castPoint)
//  EffectFired fighter, slot, pos (cone: caster, projectile: muzzle, burst: centre, lob: hand), dir, amount = cone range or radius. Not sent for dashes
//  Hit         fighter = attacker, other = victim, slot, pos on the victim, dir = push direction, amount = damage
//  WallHit     fighter = owner of a projectile that struck a wall or the border, pos, dir = travel direction
//  DashStart, DashEnd  fighter, slot, pos, dir, amount = chained hops so far
//  HopMissed   fighter pressed too early: this landing ends the chain
//  Landed      fighter = who threw it, slot, pos, amount = radius
//  Detonated   fighter = who threw it, slot, pos, amount = radius
//  Blinded     fighter = attacker, other = victim, amount = seconds
//  WeaponSwap  fighter, amount = shots, 0 = back to the first weapon
//  RageFull, RageOver  fighter
//  Reload      fighter, amount = seconds it takes
//  EchoStart   fighter = who dashed, slot, pos, dir, amount = seconds it runs
//  Purged      fighter, amount = delayed damage wiped away
//  Executed    fighter = attacker, other = victim, pos: comes with a Hit that took all the health that was left
//  Death       fighter = who died, other = killer
//  Respawn     fighter, pos: placed at home (dummy respawn, or everybody on a new round); do not interpolate across it
//  RoundWon    fighter = a surviving winner, other = -1, amount = winning team (-1 and fighter -1 on a draw)
//  RoundStart  the countdown is over, fight
enum class EventKind : uint8_t { CastStart, EffectFired, Hit, WallHit, DashStart, DashEnd, Death, Respawn, RoundWon, RoundStart,
  HopMissed, Landed, Detonated, Blinded, WeaponSwap, RageFull, RageOver, Reload, EchoStart, Purged, Executed };
struct Event { EventKind kind{}; int fighter = -1, other = -1, slot = -1; glm::vec2 pos{0}, dir{0,1}; float amount = 0; std::string fx; };
enum class Phase : uint8_t { Countdown, Fighting, RoundOver };
class World {
public:
  static constexpr float kStep = 1.f / 60.f;
  static constexpr int kMostBleeds = 3;
  static constexpr float kCountdown = 1.5f, kRoundOver = 3.f, kDummyRespawn = 2.f, kBuffer = .15f;
  World(ArenaDef arena, std::vector<CharacterDef> defs, uint32_t seed = 1);
  int addFighter(int def, int team, Brain, glm::vec2 pos);
  void step(const Input& human);                         // advance exactly kStep; clears and refills events
  void step(const Input* byFighter, size_t count);       // the same with an input for each fighter; only Brain::Human ones are used
  void playTo(int rounds) { toWin_ = rounds; }           // whoever wins this many wins the match, 0 = it never ends
  void restart();                                        // new round, keeps the score
  Input botInput(const Fighter&);                        // works for any brain, so a human seat can be put on autopilot
  const std::vector<Fighter>& fighters() const { return fighters_; }
  const std::vector<Projectile>& projectiles() const { return projectiles_; }
  const std::vector<Lob>& lobs() const { return lobs_; }
  const std::vector<Zone>& zones() const { return zones_; }
  const std::vector<Echo>& echoes() const { return echoes_; }
  const std::vector<Effect>& castEffects(const Fighter& f) const { return def(f.def).abilities[f.castSlot].list(f.castRaged); }  // of the cast in progress
  const std::vector<Event>& events() const { return events_; }
  const CharacterDef& def(int i) const { return fixed_->defs[size_t(i)]; }
  const ArenaDef& arena() const { return fixed_->arena; }
  Phase phase() const { return phase_; } float phaseTime() const { return phaseTime_; }  // seconds since the phase began
  int score(int team) const { return score_[team & 1]; }
  int roundsToWin() const { return toWin_; }
  bool matchOver() const { return toWin_ > 0 && (score_[0] >= toWin_ || score_[1] >= toWin_); }   // stays in RoundOver from then on
  bool clearSight(glm::vec2 a, glm::vec2 b) const;            // no tall wall between two points
  bool canSee(const Fighter& viewer, const Fighter& target) const; // any part of the target is in view and the viewer isn't blinded; fighters only know about opponents they can see
  bool blocked(glm::vec2 a, glm::vec2 b, float radius) const; // swept circle against non-low walls and the border
  // Copying a world is cheap: copies share what never changes. Two worlds made and fed alike stay equal to the last bit,
  // which online play relies on. Everything that changes goes through state.cpp, so add new members there too.
  uint32_t checksum() const;
  std::vector<uint8_t> save() const;
  bool load(const std::vector<uint8_t>&);                     // from a world with the same fighters; false and unchanged if it makes no sense
private:
  struct Fixed { ArenaDef arena; std::vector<CharacterDef> defs;
    std::vector<uint8_t> grid; int gridW = 0, gridH = 0; float gridCell = .5f; };  // walkable cells for bot paths
  std::shared_ptr<const Fixed> fixed_;
  std::vector<Fighter> fighters_; std::vector<Projectile> projectiles_;
  std::vector<Lob> lobs_; std::vector<Zone> zones_; std::vector<Echo> echoes_;
  std::vector<Event> events_; Phase phase_ = Phase::Countdown; float phaseTime_ = 0; int score_[2]{}; int toWin_ = 0; uint32_t rng_ = 1;
  struct Ops; friend struct Ops;
  struct Memory {  // per fighter: what does not concern the app
    float buffer[SlotCount]{}; bool held[SlotCount]{}, spent[SlotCount]{};
    size_t nextEffect = 0; float dashLeft = 0; glm::vec2 dashVel{0}; Effect dash; uint64_t dashHits = 0; float castReach = 0; float flinch = 0;
    bool hopQueued = false; float grounded = 0;           // a well timed press waits for the landing; seconds since the last one
    int lastHitBy = -1;
    glm::vec2 dashFrom{0}; float sinceShot = 0, calm = 0, woundRate = 0, bleedRate = 0, bleedNext = 0; int bleedBy = -1, bleedSlot = -1;
    // bot
    int target = -1, dodged = 0; float think = 0, seenAge = 0, aimError = 0, lead = 1, strafe = 1, strafeTime = 0, pathTime = 0;
    float evade = 0, stuckTime = 0, want = 1; glm::vec2 seenPos{0}, seenVel{0}, evadeDir{0}, waypoint{0}, stuckPos{0}, heading{0};
    bool visible = false; float lost = 0; int avoided = 0, pick = 0; bool attack = false, skill = false, hopping = false, dashIn = false, dashOut = false, detour = false;
  };
  std::vector<Memory> memory_; std::vector<Event> pending_;
  std::vector<int> made_;                               // things each fighter has thrown so far
  int newId(int owner);                                 // counted per owner, so what one player does never renames what another one threw
  template <class Archive> static bool all(Archive&, World&);
  bool sane() const;
};
}
