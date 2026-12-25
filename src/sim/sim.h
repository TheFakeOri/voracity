#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include <glm/glm.hpp>
namespace vor {
struct Ground;
// Units: metres, seconds, radians. slow is a fraction (0.3 = 30% slower). knockback is the initial push speed in m/s,
// which dies out quickly (distance is about knockback / 9). JSON files give angles in degrees.
// Abilities are data: a list of effects run on a timeline. New characters need only a new JSON file.
// Aid only does what heal, shield, haste and hear say, which every kind may carry as well. Place puts a thing into the world, Trigger sets
// the caster's own things off, Summon calls a creature, Become turns the caster into another character.
enum class EffectKind : uint8_t { MeleeCone, Projectile, Dash, AreaBurst, Lob, SwapWeapon, Aid, Place, Trigger, Summon, Become };
// ---- Lasting effects: a bleeding wound, a slow, a stun. Any ability can put any of them on somebody (Effect::apply), and a character file can
// define its own under "lasting". What one does counts per stack and is multiplied by the `power` it was given.
enum class Wear : uint8_t { Together, OneByOne };   // Together: one clock for all stacks. A new stack renews it, and at the end they all go. OneByOne: each time the clock runs out, one stack goes
struct LastingDef { std::string id, name, icon;
  bool good = false;                           // helps whoever has it
  int most = 1;                                // this many stacks at once; 1 = a new one only renews it
  float time = 4; Wear wear = Wear::Together;  // seconds, unless the ability says something else
  float damage = 0;                            // per second, dealt every kLastingTick
  float slow = 0, haste = 0;                   // fractions of the run speed
  float boost = 0, frail = 0;                  // a fraction more damage dealt, and taken
  bool stun = false, blind = false;
  // With all its stacks it sets off another effect for so long. Until that is over it neither grows nor wears off, then all its stacks are gone.
  std::string full; int fullIndex = -1; float fullTime = 0; };
// Those that every character file can use. Their numbers are 1, so `power` is the slow, the damage per second and so on.
enum Shared { Stun = 0, Slow, Blind, Bleed, Lit, Haste, Boost, SharedCount };
struct Apply { std::string what; int index = -1; int stacks = 1; float time = 0, power = 1, chance = 1; bool self = false; };   // time 0 = as long as its definition says; self: for the caster instead of whoever is hit
struct CharacterDef;
std::vector<LastingDef> lastingOf(const std::vector<CharacterDef>&);    // all of them: the common ones, then those of each character. Status::kind and Apply::index are places in this list
struct Status { int kind = 0, stacks = 1; float left = 0, lasts = 0, power = 1; int by = 0, slot = -1; float next = 0; };   // lasts: what `left` started from; next: seconds until it hurts again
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
  // stun, slow, blind, haste, boost and light are short forms of the common lasting effects, and so is this one: a stack of Bleed.
  float bleed = 0, bleedTime = 0;              // damage per second and stack, for bleedTime seconds
  std::vector<Apply> apply;                    // lasting effects for whoever is hit, or for the caster
  float execute = 0;                           // a victim left with this share of its health or less dies
  bool toAim = false;                          // Dash: ends at the aimed point if that is closer than range
  float echo = 0;                              // Dash with hitOnPass: this long after it ends a shadow repeats it along the same path
  float purge = 0;                             // share of the caster's own delayed damage (see GritDef) that is wiped away
  float angle = 0;                             // Projectile: turned off the aim. Place and Summon: turned off the caster's direction
  float splash = 0;                            // Projectile: bursts where it ends and hurts everybody this close
  // For whoever does it. Things give it to whoever sets them off, creatures to their owner as well.
  float heal = 0, shield = 0, shieldTime = 6, haste = 0, hasteTime = 0;   // haste is a fraction (0.3 = 30% faster)
  float hear = 0;                              // seconds of hearing opponents through walls
  int light = 0;                               // stacks of Lit for the victim, see BeamDef
  float boost = 0, boostTime = 0;              // a fraction more damage dealt
  int supply = 0, material = 0;                // this many of the next buildings are made of a better material, see ThingDef::better
  // Place, Lob (where it goes off) and Trigger: a thing of this character. Summon and Become: a character id. Aid: an ability that has to be found
  // (AbilityDef::found); whoever plays this character gets `amount` of it, and only others get the heal and shield of the effect.
  // The index is filled in by link(); for an ability it is slot * kCarried + choice.
  std::string what; int index = -1, amount = 1;
  bool anywhere = false;                       // Place: at a random spot of the arena instead of where the caster aims
  float lasts = 0;                             // Become: seconds until it wears off, 0 = for good
  bool tribute = false;                        // Summon: takes the place of a noble creature, which is given up for it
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
  bool onRelease = false;                       // starts when the key is let go; until then the player sees where it will go and can choose
  int charges = 1;                              // can be saved up; the cooldown is what one of them takes to come back
  bool needsNoble = false;                      // only with a noble creature in the world, and then instead of the choices without this
  int found = 0;                                // not there until it is found: a weapon once, anything else up to this many, and each use takes one. 0 = always there
  bool exists() const { return !effects.empty(); }
  const std::vector<Effect>& list(bool enraged) const { return enraged && !raged.empty() ? raged : effects; } };
// The first six are pressed by the player; every kit has Attack, Skill and Dash, the others are optional.
// AltAttack replaces Attack while the other weapon is out, SwapBack puts that weapon away after its last shot.
enum Slot { Attack = 0, Skill = 1, Dash = 2, Skill2 = 3, Skill3 = 4, Ult = 5, AltAttack = 6, SwapBack = 7, SlotCount = 8 };
constexpr int kInputSlots = 6;
constexpr int kCarried = 8;                     // abilities to be found are among the first eight choices of their slot
enum Rarity : uint8_t { None = 0, Common = 1, Rare = 2, Epic = 3, Mythic = 4 };   // of a weapon that was found
constexpr int kRarities = 4;
struct SwapDef { std::string name, clipPrefix; float speed = 1; };  // the other weapon: clips with this prefix replace the normal ones; speed: share of the run speed
// Rage fills with damage dealt. Once full it lasts `lasts` seconds and drains, longer while hits keep landing.
struct RageDef { float full = 0;               // damage that fills it, 0 = this character has no rage
  float calm = 4, decay = .1f;                 // a meter that isn't full yet: seconds without dealing damage before it drops, and how much per second
  float lasts = 8, refill = .3f;               // at full rage: seconds, and how much hits still count towards the meter
  float speed = 1, reload = 1;                 // at full rage: factor on the run speed, and how many times faster reloading is
  std::string clipPrefix, meter;               // clips with this prefix replace the normal ones; meter: pictures for the HUD
  bool exists() const { return full > 0; } };
struct GritDef { float share = 0, time = 0; };  // this share of the damage taken arrives late, spread over `time` seconds
// Light thrown ahead. Opponents in it get lit, one stack after the other. Lit opponents are louder, and whoever hunts by it hits them harder.
struct BeamDef { float length = 0, halfAngle = 0, hunts = 0; };          // hunts: a fraction more damage per stack of Lit; not only for those with a beam
struct SummonDef { float life = 0, enter = 0; bool boss = false, noble = false, flies = false; };   // life above zero = a creature that others call
struct Wall { glm::vec2 center{0}, half{1}; float angle = 0; bool circle = false; bool low = false;  // circle: radius = half.x; low: blocks movement, not projectiles
  float height = 2.5f, core = 1;               // metres; core: share of `half` that is as tall as `height` (a pillar is thinner than its plinth)
  static constexpr float kTall = 1.8f;         // from here on it hides a standing fighter
  bool tall() const { return height >= kTall; } };
// Something a character puts into the world: a wall, a trap, a camera, a chest.
struct ThingDef { std::string id, name;
  float radius = .4f, health = 0;              // for being hit; without health nothing can hurt it
  float arm = 0, life = 20;                    // seconds until it works, and until it is gone, both from the start
  float trigger = 0; bool own = false;         // goes off when an opponent (own: somebody of its own side) comes this close; 0 = not by touch
  bool anyone = false;                         // goes off for both sides
  float fuse = 0; int uses = 1; float rearm = 0; // fuse: goes off by itself, this long after arming. After the last use it is gone
  std::vector<Effect> effects;                 // when it goes off; area bursts around itself, the rest for whoever set it off
  std::string group; int limit = 1;            // its owner can have this many of the group, the oldest one goes
  std::vector<Wall> walls;                     // stands in the way, relative to itself
  float grid = 0;                              // stands on a grid this wide, square to it
  glm::vec2 half{0}; float area = 0;           // who counts as inside: a box, or a circle of `area`
  float haste = 0, boost = 0, quick = 0;       // for its own side inside: faster, more damage, cooldowns run this much faster
  float slow = 0, damage = 0;                  // for opponents inside; damage per second
  bool hides = false;                          // nobody outside sees its own side inside
  float smoke = 0, sight = 0, mirror = 0;      // smoke: nobody sees through it. sight: shows opponents this close. mirror: seconds it sends shots back after going off
  bool follows = false, pickup = false;        // follows: stays with its owner. pickup: only for somebody who has a use for it
  struct Loot { std::vector<std::string> things; std::vector<int> index; float at = 0; };
  std::vector<Loot> loot;                      // each time one of `things` is thrown out: after arming, or with a trigger once somebody who looks for such things has opened it
  float odds[kRarities]{1, 0, 0, 0};           // how likely each rarity is for the weapons among them
  float lingers = 0;                           // stays this long after it went off for the last time
  std::string better[2]; int upgrade[2]{-1, -1};  // the same out of a better material
};
// Chests that turn up at random places while somebody plays this character, so that there is something to find.
struct FindsDef { int start = 0, most = 0; float every = 8;               // so many at the start of a round, a new one every so many seconds while there are fewer than `most`
  struct Chest { std::string thing; int index = -1; float weight = 1; }; std::vector<Chest> chests;
  float damage[kRarities]{1, 1.2f, 1.45f, 1.75f};                       // what the rarity of a weapon does to its damage
  bool exists() const { return most > 0 && !chests.empty(); } };
struct CharacterDef { std::string id, name, model; float modelScale = 1, modelYaw = 0, health = 100, speed = 5, radius = .45f;
  glm::vec3 color{1}; AbilityDef abilities[SlotCount]; SwapDef swap; RageDef rage; GritDef grit;
  std::vector<std::pair<std::string,std::string>> clips;  // role (idle, run, hit, death...) -> clip name in the model
  std::vector<AbilityDef> more[kInputSlots];   // further choices for a slot. The player turns through them, unless they are
  bool dealt[kInputSlots]{};                   // dealt like cards, a new one after each use
  std::vector<ThingDef> things; BeamDef beam; SummonDef summon; FindsDef finds;
  std::vector<LastingDef> lasting;             // its own lasting effects
  bool blind = false;                          // sees no opponents and nothing of theirs, only the noise they make (see Noise)
  bool hidden = false;                         // can't be chosen: a creature, or another form of somebody
  float girth = 0;                             // for walls, where it isn't the radius
  float width() const { return girth > 0 ? girth : radius; }
  int choices(int slot) const { return slot < kInputSlots ? 1 + int(more[slot].size()) : 1; }
  const AbilityDef& ability(int slot, int pick) const { return pick <= 0 || slot >= kInputSlots || size_t(pick) > more[slot].size() ? abilities[slot] : more[slot][size_t(pick - 1)]; } };
struct PropDef { std::string model; glm::vec3 pos{0}; float yaw = 0; glm::vec3 scale{1}; };
struct LightDef { glm::vec3 pos{0}, color{1}; float radius = 6; bool flicker = false; };
struct ArenaDef { std::string name, environment; glm::vec2 half{14,10}; std::vector<Wall> walls; std::vector<PropDef> props;
  std::vector<LightDef> lights; std::vector<glm::vec2> spawns; };  // spawn 0 = player, 1 = opponent
bool loadCharacter(const std::string& path, CharacterDef&, std::string& error);
bool loadArena(const std::string& path, ArenaDef&, std::string& error);
// Fills in Effect::index and its like once all characters are known. False if somebody asks for a thing or a character that isn't there.
bool link(std::vector<CharacterDef>&, std::string& error);

struct Input { glm::vec2 move{0}; glm::vec2 aim{0,1}; bool hold[SlotCount]{}; int turn = 0; };  // aim = world point under the mouse; turn: next (1) or previous (-1) choice, of the held slot that has any, or else of the attack
enum class Brain : uint8_t { Human, Dummy, Bot, Creature }; // Dummy stands and respawns; Bot moves, dodges and fights; a Creature serves its owner and isn't there (Act::Dead) until it is called
enum class Act : uint8_t { Idle, Run, Cast, Hit, Dead };
struct Fighter { int id = 0; int def = 0; int team = 0; Brain brain{}; glm::vec2 pos{0}, vel{0}, knock{0}; float facing = 0;
  float health = 0, invulnerable = 0; Act act = Act::Idle; float actTime = 0;
  // What the lasting effects add up to. These follow from `lasting`, so only World::Ops::inflict and wear change them.
  float stunned = 0, slowed = 0, slowAmount = 0;           // seconds, seconds, a fraction
  float blinded = 0, blindFor = 0;                         // seconds left, and how long this blindness was at first
  float haste = 0, hasted = 0, boost = 0, boosted = 0, frail = 0;   // fractions, and seconds they last
  int lit = 0;                                             // stacks
  int castSlot = -1; float castTime = 0; glm::vec2 castDir{0,1}; bool dashing = false;
  float cooldown[SlotCount]{}; float respawn = 0; glm::vec2 home{0};
  glm::vec2 castPoint{0};     // world point aimed at by the current cast, fixed at its start: where a ranged AreaBurst or a Lob lands
  bool swapped = false; int shots = 0;        // the other weapon is out, shots left in it
  int hops = 0; float air = 0; bool hopMissed = false;    // chained hops so far, seconds until the feet touch the ground, pressed too early
  float rage = 0; bool enraged = false, castRaged = false; // rage 0..1; enraged from the moment it is full until it is empty; castRaged: the current cast started enraged
  int shells = 0; float reload = 0, reloadFor = 0;         // shots left in the gun; seconds until it is loaded again, 0 = not reloading, and how long that takes in all
  float wound = 0;                                         // delayed damage still to come
  std::vector<Status> lasting;                             // the lasting effects on it, oldest first
  int owner = -1; float life = 0, entering = 0;            // creatures: whose they are, seconds left, seconds until they can act
  int self = 0; float form = 0; float rest[SlotCount]{};   // the character chosen for the match; seconds left in another form, 0 = no limit; cooldowns of the form it isn't in
  uint8_t pick[kInputSlots]{}; uint8_t castPick = 0;       // the choice for each slot, and the one the current cast began with
  uint8_t magazine[8]{};                                   // what is left in the weapons that aren't in hand
  uint8_t bag[kInputSlots][kCarried]{};                    // what was found in this round: of the attack the Rarity of each weapon, of the others how many are left
  float stock[kInputSlots]{};                              // charges, for abilities that have more than one
  float shield = 0, shielded = 0;                          // takes damage first, and seconds it lasts
  float hearing = 0, shown = 0;                            // seconds: hears every opponent, is visible to the other side wherever it is
  int material = 0, supply = 0;                            // what the next `supply` buildings are made of, 0 = the usual
  float ground = 0, power = 0, quick = 0, mud = 0; bool cover = false; };  // from the things it stands on: faster, stronger, quicker cooldowns, slower, out of sight
struct Projectile { int id = 0, owner = 0, team = 0; glm::vec2 pos{0}, vel{0}; float radius = .2f, travelled = 0; Effect effect;
  uint64_t hitMask = 0; int slot = -1; };  // fighters already hit, one bit per id
struct Lob { int id = 0, owner = 0, team = 0, slot = -1; glm::vec2 from{0}, to{0}; float time = 0, flight = 0; Effect effect;  // goes off at flight + effect.fuse
  bool landed() const { return time >= flight; }
  glm::vec2 pos() const { return landed() || flight <= 0 ? to : from + (to - from) * (time / flight); } };
struct Echo { int id = 0, owner = 0, team = 0, slot = -1; glm::vec2 from{0}, to{0}; float time = 0, duration = .2f, radius = .5f; Effect effect; uint64_t hitMask = 0;  // the shadow of a dash; time < 0 = still to come
  float along() const { return duration <= 0 ? 1.f : glm::clamp(time / duration, 0.f, 1.f); } glm::vec2 pos() const { return from + (to - from) * along(); } };
struct Thing { int id = 0, owner = 0, team = 0, slot = -1; int16_t def = 0, kind = 0;     // kind: index in CharacterDef::things of character `def`
  glm::vec2 pos{0}; float angle = 0, health = 0, age = 0; int uses = 0; float since = 100;     // times it went off, seconds since the last time
  int by = -1; int next = 0, loot = 0; float tick = 0; int from = -1; uint8_t gone = 0; int taker = -1; uint8_t rarity = 0; };   // gone: 1 its time is over, 2 destroyed, 3 taken by `taker`  // who set it off, its next effect, loot thrown out so far; from: id of the thing it came out of; rarity: of the weapon that lies there
// A noise that somebody can hear who is blind or listens: a light in the dark at the place where it was made. Noises that no ear can catch
// aren't kept, so the list is empty in most fights.
struct Noise { int owner = 0; glm::vec2 pos{0}; float loud = 1, age = 0, life = 1; uint64_t ears = 0;   // ears: who hears it, one bit per fighter
  int lit = 0; bool body = true; };                        // stacks of Lit on whoever made it; body: made by the body itself, not by what it threw or built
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
//  Afflicted   fighter = who did it, other = who has it, slot, amount = stacks it has now, fx = id of the lasting effect. Only when there are more than before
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
//  Picked      fighter, slot, amount = the choice it turned to
//  Placed      fighter = owner, other = thing, slot, pos, dir, fx = id of its kind; the same for the next four
//  Sprung      it went off; slot = -1
//  Struck      somebody hit it, amount = damage
//  Gone        amount: 1 its time is over, 2 destroyed, 3 taken; slot = by whom
//  Reflected   it sent a shot back, pos, dir = the new direction
//  Summoned    fighter = the creature, other = owner, pos, dir. Expired: its time is over (without a Death)
//  Tribute     fighter = the creature that is given up, amount = its character. The new one follows with Summoned under the same id
//  Became      fighter, amount = the character it is from now on
//  Aided       fighter, amount = health or shield given, fx = "heal", "shield", "boost", "supply", "haste" or "hear".
//              fx = "found": slot and pick tell what it was, amount = its rarity (attack) or how many there are now
//  ShieldBroke fighter
// def and pick belong to CastStart, EffectFired and Reload: the character and the choice at that moment.
enum class EventKind : uint8_t { CastStart, EffectFired, Hit, WallHit, DashStart, DashEnd, Death, Respawn, RoundWon, RoundStart,
  HopMissed, Landed, Detonated, Blinded, WeaponSwap, RageFull, RageOver, Reload, EchoStart, Purged, Executed,
  Picked, Placed, Sprung, Struck, Gone, Reflected, Summoned, Expired, Tribute, Became, Aided, ShieldBroke, Afflicted };
struct Event { EventKind kind{}; int fighter = -1, other = -1, slot = -1; glm::vec2 pos{0}, dir{0,1}; float amount = 0; std::string fx; int def = -1, pick = 0; };
enum class Phase : uint8_t { Countdown, Fighting, RoundOver };
class World {
public:
  static constexpr float kStep = 1.f / 60.f;
  static constexpr float kLastingTick = .5f;             // seconds between two bites of a lasting effect that hurts
  static constexpr float kPullOut = .35f;                // seconds until a weapon just turned to can fire
  static constexpr float kCountdown = 1.5f, kRoundOver = 3.f, kDummyRespawn = 2.f, kBuffer = .15f;
  World(ArenaDef arena, std::vector<CharacterDef> defs, uint32_t seed = 1);
  int addFighter(int def, int team, Brain, glm::vec2 pos);
  void seat();                                           // makes room for the creatures of the fighters; to be called after the last addFighter, or the first step does it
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
  const std::vector<Thing>& things() const { return things_; }
  const std::vector<Noise>& noises() const { return noises_; }
  bool hears(const Fighter& f, const Noise& n) const { return n.ears >> unsigned(f.id) & 1; }
  bool byEar(const Fighter& f) const { return f.act != Act::Dead && (f.hearing > 0 || def(f.def).blind); }   // sees noises as lights
  const LastingDef& lasting(int kind) const { return fixed_->lasting[size_t(kind)]; }
  int stacks(const Fighter& f, int kind) const { for (const Status& s : f.lasting) if (s.kind == kind) return s.stacks; return 0; }
  const ThingDef& kind(const Thing& t) const { return def(t.def).things[size_t(t.kind)]; }
  const AbilityDef& casting(const Fighter& f) const { return def(f.def).ability(f.castSlot, f.castPick); }   // the cast in progress
  const std::vector<Effect>& castEffects(const Fighter& f) const { return casting(f).list(f.castRaged); }
  int choice(const Fighter& f, int slot) const;              // what pressing the key would do now, for ability()
  const AbilityDef& ability(const Fighter& f, int slot) const { return def(f.def).ability(slot, choice(f, slot)); }
  bool owns(const Fighter& f, int slot, int pick) const;     // false for what has yet to be found
  bool owns(const Fighter& f, int slot) const { return owns(f, slot, choice(f, slot)); }
  float strength(const Fighter& f, int slot, int pick) const; // factor on the damage: how rare the weapon is
  bool opens(const Fighter& f, const Thing& t) const;        // a chest that is still closed, and this fighter can open it
  float wait(const Fighter& f, int slot) const;              // seconds until it can be used again
  const Fighter* creature(int owner, bool boss) const;       // the one in the world, or null
  struct Spot { glm::vec2 pos{0}; float angle = 0; int def = -1, kind = -1; };
  bool spot(const Fighter& f, int slot, glm::vec2 aim, Spot& out) const;   // where the thing of this ability would go
  void spot(const Fighter& f, const Effect& placing, glm::vec2 aim, Spot& out) const;
  const std::vector<Event>& events() const { return events_; }
  const CharacterDef& def(int i) const { return fixed_->defs[size_t(i)]; }
  const ArenaDef& arena() const { return fixed_->arena; }
  Phase phase() const { return phase_; } float phaseTime() const { return phaseTime_; }  // seconds since the phase began
  int score(int team) const { return score_[team & 1]; }
  int roundsToWin() const { return toWin_; }
  bool matchOver() const { return toWin_ > 0 && (score_[0] >= toWin_ || score_[1] >= toWin_); }   // stays in RoundOver from then on
  bool clearSight(glm::vec2 a, glm::vec2 b) const;            // no tall wall between two points
  bool canSee(const Fighter& viewer, const Fighter& target) const; // any part of the target is in view and the viewer isn't blind; fighters only know about opponents they can see or hear
  bool blocked(glm::vec2 a, glm::vec2 b, float radius) const; // swept circle against non-low walls and the border
  const std::vector<Wall>& built() const { return built_; }   // the walls of the things
  // Copying a world is cheap: copies share what never changes. Two worlds made and fed alike stay equal to the last bit,
  // which online play relies on. Everything that changes goes through state.cpp, so add new members there too.
  uint32_t checksum() const;
  std::vector<uint8_t> save() const;
  bool load(const std::vector<uint8_t>&);                     // from a world with the same fighters; false and unchanged if it makes no sense
private:
  struct Fixed { ArenaDef arena; std::vector<CharacterDef> defs; std::vector<LastingDef> lasting;
    std::vector<uint8_t> grid; int gridW = 0, gridH = 0; float gridCell = .5f;     // walkable cells for bot paths
    std::vector<glm::vec2> open; };                                               // the middle of each cell that can be reached from the first spawn
  std::shared_ptr<const Fixed> fixed_;
  std::vector<Fighter> fighters_; std::vector<Projectile> projectiles_;
  std::vector<Lob> lobs_; std::vector<Zone> zones_; std::vector<Echo> echoes_; std::vector<Thing> things_; std::vector<Noise> noises_;
  std::vector<Wall> built_; std::vector<int> builtBy_;       // follows from things_: their walls, and the id each belongs to
  bool seated_ = false;
  void rebuild();
  Ground ground() const;
  std::vector<Event> events_; Phase phase_ = Phase::Countdown; float phaseTime_ = 0; int score_[2]{}; int toWin_ = 0; uint32_t rng_ = 1;
  struct Ops; friend struct Ops;
  struct Memory {  // per fighter: what does not concern the app
    float buffer[SlotCount]{}; bool held[SlotCount]{}, spent[SlotCount]{};
    size_t nextEffect = 0; float dashLeft = 0; glm::vec2 dashVel{0}; Effect dash; uint64_t dashHits = 0; float castReach = 0; float flinch = 0;
    bool hopQueued = false; float grounded = 0;           // a well timed press waits for the landing; seconds since the last one
    int lastHitBy = -1;
    bool stocked = false; float chest = 0;                // the chests of the round are out; seconds until the next one
    glm::vec2 dashFrom{0}; float sinceShot = 0, calm = 0, woundRate = 0;
    float inLight = 0, stride = 0, breath = 0;            // seconds in somebody's beam; metres since the last step, seconds until the next breath
    // bot
    int target = -1, dodged = 0; float think = 0, seenAge = 0, aimError = 0, lead = 1, strafe = 1, strafeTime = 0, pathTime = 0;
    float evade = 0, stuckTime = 0, want = 1; glm::vec2 seenPos{0}, seenVel{0}, evadeDir{0}, waypoint{0}, stuckPos{0}, heading{0};
    int task = -1, taskPick = 0, arm = 0; float taskTime = 0; glm::vec2 taskAim{0};   // a move that has to be chosen or placed first; the weapon it wants
    bool visible = false; float lost = 0; int avoided = 0, pick = 0; bool attack = false, skill = false, hopping = false, dashIn = false, dashOut = false;
  };
  std::vector<Memory> memory_; std::vector<Event> pending_;
  std::vector<int> made_;                               // things each fighter has thrown so far
  int newId(int owner);                                 // counted per owner, so what one player does never renames what another one threw
  template <class Archive> static bool all(Archive&, World&);
  bool sane() const;
};
}
