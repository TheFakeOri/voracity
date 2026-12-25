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
enum class EffectKind : uint8_t { MeleeCone, Projectile, Dash, AreaBurst };
struct Effect {
  EffectKind kind{}; float at = 0;             // seconds after the cast starts
  float damage = 0, knockback = 0, stun = 0, slow = 0, slowTime = 0;
  float range = 0, radius = 0, halfAngle = 0;  // MeleeCone: range+halfAngle. AreaBurst: radius at range towards aim (0 = on self)
  float speed = 0, duration = 0;               // Projectile: speed, range, radius. Dash: range over duration
  float angle = 0;                             // Projectile: turned away from the aim by this much, for spreads
  bool pierce = false, invulnerable = false, hitOnPass = false; // Dash flags; hitOnPass uses damage/radius
  std::string fx;                              // visual id for the app
};
struct AbilityDef { std::string id, name, clip, fx; float cooldown = 1, castTime = 0, recover = 0, moveScale = 1; std::vector<Effect> effects; };
enum Slot { Attack = 0, Skill = 1, Dash = 2, SlotCount = 3 };
struct CharacterDef { std::string id, name, model; float modelScale = 1, modelYaw = 0, health = 100, speed = 5, radius = .45f;
  glm::vec3 color{1}; AbilityDef abilities[SlotCount];
  std::vector<AbilityDef> loadout;             // basic attacks of further weapons; weapon 0 is abilities[Attack], weapon n is loadout[n - 1]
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
  int weapon = 0;                              // in the hand; back to 0 on every respawn
  glm::vec2 castPoint{0}; };  // world point aimed at by the current cast, fixed at its start: where a ranged AreaBurst lands
struct Projectile { int id = 0, owner = 0, team = 0; glm::vec2 pos{0}, vel{0}; float radius = .2f, travelled = 0; Effect effect;
  uint64_t hitMask = 0; int slot = -1; };  // fighters already hit, one bit per id
// Fighter::id is its index in World::fighters(). castTime counts up from the start of the cast; cooldown[] counts down.
// Event fields: `fighter` acts and `other` is acted upon.
//  CastStart   fighter, slot, pos, dir, amount = seconds until the first effect, fx = ability fx (area marker: Fighter::castPoint)
//  EffectFired fighter, slot, pos (cone: caster, projectile: muzzle, burst: centre), dir, amount = cone range or radius. Not sent for dashes
//  Hit         fighter = attacker, other = victim, slot, pos on the victim, dir = push direction, amount = damage
//  WallHit     fighter = owner of a projectile that struck a wall or the border, pos, dir = travel direction
//  DashStart, DashEnd  fighter, slot, pos, dir
//  Death       fighter = who died, other = killer
//  Respawn     fighter, pos: placed at home (dummy respawn, or everybody on a new round); do not interpolate across it
//  RoundWon    fighter = a surviving winner, other = -1, amount = winning team (-1 and fighter -1 on a draw)
//  RoundStart  the countdown is over, fight
enum class EventKind : uint8_t { CastStart, EffectFired, Hit, WallHit, DashStart, DashEnd, Death, Respawn, RoundWon, RoundStart };
struct Event { EventKind kind{}; int fighter = -1, other = -1, slot = -1; glm::vec2 pos{0}, dir{0,1}; float amount = 0; std::string fx; };
enum class Phase : uint8_t { Countdown, Fighting, RoundOver };
class World {
public:
  static constexpr float kStep = 1.f / 60.f;
  static constexpr float kCountdown = 1.5f, kRoundOver = 3.f, kDummyRespawn = 2.f, kBuffer = .15f;
  World(ArenaDef arena, std::vector<CharacterDef> defs, uint32_t seed = 1);
  int addFighter(int def, int team, Brain, glm::vec2 pos);
  void step(const Input& human);                         // advance exactly kStep; clears and refills events
  void restart();                                        // new round, keeps the score
  bool changeForm(int fighter, int def);                 // turns into another character on the spot, with the same share of health
  bool setWeapon(int fighter, int weapon);               // false when there is no such weapon, or the current one is in use
  Input botInput(const Fighter&);                        // works for any brain, so a human seat can be put on autopilot
  const std::vector<Fighter>& fighters() const { return fighters_; }
  const std::vector<Projectile>& projectiles() const { return projectiles_; }
  const std::vector<Event>& events() const { return events_; }
  const CharacterDef& def(int i) const { return defs_[size_t(i)]; }
  const AbilityDef& ability(const Fighter& f, int slot) const { const CharacterDef& d = def(f.def); return slot == Attack && f.weapon > 0 ? d.loadout[size_t(f.weapon - 1)] : d.abilities[slot]; }
  const ArenaDef& arena() const { return arena_; }
  Phase phase() const { return phase_; } float phaseTime() const { return phaseTime_; }  // seconds since the phase began
 
  int score(int team) const { return score_[team & 1]; }
  bool clearSight(glm::vec2 a, glm::vec2 b) const;            // no tall wall between two points
  bool canSee(const Fighter& viewer, const Fighter& target) const; // any part of the target is in view; fighters only know about opponents they can see
  bool blocked(glm::vec2 a, glm::vec2 b, float radius) const; // swept circle against non-low walls and the border
private:
  ArenaDef arena_; std::vector<CharacterDef> defs_; std::vector<Fighter> fighters_; std::vector<Projectile> projectiles_;
  std::vector<Event> events_; Phase phase_ = Phase::Countdown; float phaseTime_ = 0; int score_[2]{}; int nextId_ = 1; uint32_t rng_ = 1;
  struct Ops; friend struct Ops;
  struct Memory {  // per fighter: what does not concern the app
    float buffer[SlotCount]{}; bool held[SlotCount]{}, spent[SlotCount]{};
    size_t nextEffect = 0; float dashLeft = 0; glm::vec2 dashVel{0}; Effect dash; uint64_t dashHits = 0; float castReach = 0; float flinch = 0;
    int lastHitBy = -1;
    // bot
    int target = -1, dodged = 0; float think = 0, seenAge = 0, aimError = 0, lead = 1, strafe = 1, strafeTime = 0, pathTime = 0;
    float evade = 0, stuckTime = 0, want = 1; glm::vec2 seenPos{0}, seenVel{0}, evadeDir{0}, waypoint{0}, stuckPos{0}, heading{0};
    bool visible = false; float lost = 0; bool attack = false, skill = false, dashIn = false, dashOut = false, detour = false;
  };
  std::vector<Memory> memory_; std::vector<Event> pending_;
  std::vector<uint8_t> grid_; int gridW_ = 0, gridH_ = 0; float gridCell_ = .5f;  // walkable cells for bot paths
};
}
