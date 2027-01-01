#pragma once
#include <algorithm>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include <glm/glm.hpp>
namespace vor {
struct Ground;
// Units: metres, seconds, radians. slow is a fraction (0.3 = 30% slower). knockback is the initial push speed in m/s,
// which dies out quickly (distance is about knockback / 9). JSON files give angles in degrees.
// Abilities are data: a list of effects run on a timeline. New characters need only a new JSON file.
// Aid only does what heal, shield, haste and hear say, which every kind may carry as well. Place puts a thing into the world, Trigger sets
// the caster's own things off, Summon calls a creature, Become turns the caster into another character, Squares opens a fan of squares.
// Rift takes the caster high above the arena, from where they glide down, see GlideDef.
// Beam is held on for `duration` and follows the aim slowly, Rays strike in straight lines from a thing, Recall calls the thrown weapon home.
// Reap takes all stacks of the lasting effect `what` that the caster has put on anybody, and does its damage and heal once for each of them.
// Touch, Feed, Drag and Sprint are for somebody with a long body, see CoilDef. Touch is what the body does to whoever it touches; Feed lays an orb worth `amount`
// down `range` metres ahead; Drag pulls opponents within `range` to the head for `duration`; Sprint makes it `speed` times as fast for `amount` of its size a second.
// Hood closes over the head for `duration`, which then is as hard as the body; Storm is a wind around the fighter that carries it and all opponents within `range`
// along at `speed` for `duration`, and does `damage` every World::kScour seconds to those it presses against something.
// Storm also works for somebody without such a body, as an ability of any key: that fighter isn't carried along, and may do anything else meanwhile.
// Detonate sets off all shots of the caster that would burst (Effect::splash), wherever they are by then: it is its own damage that counts, within `radius`.
// Refit takes the caster out of the world into the hangar, see HangarDef.
// Slip, Hatch, Post and Frenzy are for a swarm, see SwarmDef: moving on while the world is slow, one more of them, telling each where to wait, and all of them on the hunt for `duration`.
// Window, Split, Borrow, Rehearse and Still are for somebody who plays with time, see ClockDef: a window into the past; a second self for `duration`, and then the choice
// between the two; a self from the future for `duration`, whose moves have to be repeated afterwards; `duration` out of the world to play what a second self
// does next; a bubble of `radius` for `duration` in which no time passes.
// Script and Mask are for somebody whose sight drives others mad, see CourtDef. Script forbids an opponent within `range` one of its abilities, which the caster chooses first, for `duration`:
// using it anyway does `damage` and adds `madness`. For the `duration` of a Mask, whoever hits the caster from within `halfAngle` of where it looks gains `madness`.
// Swing, Hurl, Moor, Counter, Ride and Toll are for somebody with a clapper on a chain, see BellDef: what it does to whoever it hits at full speed; letting go of it, at least at `speed`;
// sinking it up to `range` metres away, and swinging around it at `speed` or more for at most `duration`; changing places with it, up to `range` metres away; being dragged along by it,
// at `speed` times its own; and for `duration` every hit at full speed makes the next one stronger.
// Damage of weapons is physical, damage of abilities and of whatever they put into the world is magical, unless an effect says something else.
// Anything that makes a fighter stronger or tougher against only one of them goes through World::bonus and World::resist.
enum class DamageType : uint8_t { Physical, Magical };
constexpr int kDamageTypes = 2;
// What an object of the arena is made of, and the way something hits it: a blade does nothing to a stone wall, a rocket does. See ruin.cpp for how well each breaks each.
enum class Stuff : uint8_t { None, Wood, Stone, Iron, Bone };
enum class Force : uint8_t { Auto, None, Blade, Bullet, Blunt, Blast, Fire, Magic };      // Auto: follows from the kind of the effect, see forceOf()
constexpr int kStuffs = 5, kForces = 8;
enum class EffectKind : uint8_t { MeleeCone, Projectile, Dash, AreaBurst, Lob, SwapWeapon, Aid, Place, Trigger, Summon, Become, Squares, Beam, Rays, Recall, Reap, Rift, Touch, Feed, Drag, Sprint, Hood, Storm, Detonate, Refit, Slip, Hatch, Post, Frenzy, Window, Split, Borrow, Rehearse, Still, Script, Mask, Swing, Hurl, Moor, Counter, Ride, Toll };
// ---- Lasting effects: a bleeding wound, a slow, a stun. Any ability can put any of them on somebody (Effect::apply), and a character file can
// define its own under "lasting". What one does counts per stack and is multiplied by the `power` it was given.
enum class Wear : uint8_t { Together, OneByOne };   // Together: one clock for all stacks. A new stack renews it, and at the end they all go. OneByOne: each time the clock runs out, one stack goes
constexpr int kNoLimit = 1000000;               // for LastingDef::most: as many stacks as somebody can put there
struct LastingDef { std::string id, name, icon;
  bool good = false;                           // helps whoever has it
  int most = 1;                                // this many stacks at once; 1 = a new one only renews it, kNoLimit = any number
  bool limited() const { return most < kNoLimit; }
  float time = 4; Wear wear = Wear::Together;  // seconds, unless the ability says something else
  float damage = 0;                            // per second, dealt every kLastingTick
  float slow = 0, haste = 0;                   // fractions of the run speed
  float rate = 0;                              // a fraction faster attacks and reloads, on top of the items
  float boost = 0, frail = 0;                  // a fraction more damage dealt, and taken
  float weak[kDamageTypes]{};                  // by DamageType: a fraction more damage of only that type taken
  bool stun = false, blind = false, root = false;   // root: can neither walk nor dash, but do everything else
  bool anchor = false;                         // can walk, but use nothing that moves whoever uses it: see World::moves() and World::stuck()
  // With all its stacks it sets off another effect for so long. Until that is over it neither grows nor wears off, then all its stacks are gone.
  std::string full; int fullIndex = -1; float fullTime = 0;
  bool gauge = false;                          // only shows a number that is kept elsewhere, as Madness does: what counts or doubles stacks leaves it alone
  float skip = 0;                              // with all its stacks whoever has it is thrown this many seconds ahead, and all of them are gone
  float strike = 0; };                         // and is hurt this much on coming back, by whoever added the last one
constexpr float kForever = 1e5f;             // LastingDef::time of what stays until the round is over or something takes it off
// Louder steps and the hunter's extra damage grow only up to this many stacks of Lit.
constexpr int kLitTold = 20;
// Those that every character file can use. Their numbers are 1, so `power` is the slow, the damage per second and so on.
enum Shared { Stun = 0, Slow, Blind, Bleed, Lit, Haste, Boost, SharedCount };
struct Apply { std::string what; int index = -1; int stacks = 1; float time = 0, power = 1, chance = 1; bool self = false; };   // time 0 = as long as its definition says; self: for the caster instead of whoever is hit
struct CharacterDef;
std::vector<LastingDef> lastingOf(const std::vector<CharacterDef>&);    // all of them: the common ones, then those of each character. Status::kind and Apply::index are places in this list
struct Status { int kind = 0, stacks = 1; float left = 0, lasts = 0, power = 1; int by = 0, slot = -1; float next = 0; DamageType type = DamageType::Magical; };   // type: of whatever put the last stack there; lasts: what `left` started from; next: seconds until it hurts again
// How a shot weakens on its way: all of its damage up to `from` metres, `least` of it from `to` metres on, and evenly less in between.
struct Drop {
  float from = 0, to = 0, least = 1;
  bool exists() const { return to > 0; }
  float at(float far) const { return !exists() || far <= from ? 1.f : far >= to ? least : 1 - (1 - least) * (far - from) / (to - from); }
};
inline constexpr float kEndless = 1000;        // the range of a shot that only stops where something is in its way
struct Effect {
  EffectKind kind{}; float at = 0;             // seconds after the cast starts
  float damage = 0, knockback = 0, stun = 0, slow = 0, slowTime = 0;
  DamageType type = DamageType::Magical;       // of all its damage, also what burns or bleeds afterwards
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
  float healUpTo = 1;                          // the heal stops at this share of the full health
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
  bool tribute = false;                        // Summon: comes up where the first creature stood that was given up for it, see AbilityDef::needs
  bool over = false;                           // Dash: over walls and people. Nothing on the ground reaches whoever is up there, only shots do
  int cards = 0;                               // draws this many cards
  bool pack = false;                           // what it gives goes to all creatures of whoever does it as well
  float wounded = 0;                           // a fraction more damage to somebody who is bleeding from anything
  // Squares of a board around where it happens, square to the arena, on the lines a chess piece would move along. The first ones open `fuse`
  // seconds later and each one further out `step` after the one before it; they stay for `open` seconds. A line ends at a tall wall.
  int lines = 4, reach = 2; float size = 1.1f, step = 0, open = 4;   // lines: 4 = the diagonals, 8 = the straight ones too. reach: squares on each
  bool once = false;                           // strikes each opponent only once and all squares stay. Otherwise a square goes out under whoever steps on it
  float apart = 0;                             // Projectile: a volley side by side, this far from each other
  int bounces = 0;                             // Projectile: comes back off walls this often, and may hit everybody again. With `what` it leaves that thing where it ends
  bool cleanse = false;                        // takes every harmful lasting effect off whoever does it
  float mate = 0;                              // `execute` counts for this much more with every stack of something that makes the victim take more damage
  float tempo = 0;                             // the caster's own pieces are ready for their next order this much sooner, see ThingDef::Orders
  // For this long the weapon sends shots back: those that come within `guardReach` and `guardAngle` to either side of where the fighter looks.
  // 180 degrees is all around, and doesn't depend on having the weapon in hand.
  float guard = 0, guardReach = 1.5f, guardAngle = 1.f;
  bool web = false;                            // Dash: pulled to the aimed point, wherever the feet are running. Over low walls, up to a tall one
  bool wielded = false;                        // Projectile: this is the weapon itself. It flies on, no further than `range` from whoever threw it, who is without until they call it back
  bool heavy = false;                          // Projectile, Lob: runs along the ground or weighs too much to be sent back
  float turn = 0;                              // Beam: radians per second it can follow the aim. The thrown weapon: how fast it comes round
  Drop drop{};                                 // Projectile: damage lost on the way. With it, `range` can be left out and is kEndless then
  float head = 0;                              // Projectile: this many times the damage in the head. Only shots that are aimed up and down can hit one, see EyesDef
  int loads = 0;                               // 1: the weapon in hand is loaded at once, 2: all of them
  float bore = 0, boreLeft = .6f;              // for this many seconds the fighter's shots go through walls, and have this share of their damage left behind them
  int8_t blade = 0;                            // 1 puts the weapon into its sheath, 2 takes it out, see CharacterDef::Sheath
  float answer = 0;                            // for this long the first blow or shot does nothing, and is answered by the choice that is `from` "answer"
  bool bats = false;                           // MeleeCone: sends the caster's own things rolling that can roll, see ThingDef::roll
  bool brittle = false;                        // Projectile: goes to pieces at a wall instead of leaving its thing there
  float ring = 0;                              // Place: `count` of them in a circle this wide around the aimed point
  // Dash with hitOnPass: takes whoever it hits along. Against a wall they get `slam` more damage and are stunned for `slamStun`.
  bool carry = false; float slam = 0, slamStun = 0;
  bool through = false;                        // Projectile: nothing but the edge of the arena stops it, and with `what` it always leaves that thing at the end of its range
  float gather = 0;                            // Projectile: everybody this close to where it ends is taken there, whichever side they are on, and so is what lies around. Its damage is for each opponent among them
  bool trade = false;                          // Projectile: whoever or whatever it hits changes places with the shooter. It hits the shooter's own side too, without harm
  float warped = 0;                            // Projectile: a fraction more damage once it has gone through a portal, see ThingDef::portal
  bool spends = false;                         // AreaBurst: takes the body that did it along, see SwarmDef
  float seek = 0;                              // Projectile: turns towards an opponent ahead of it, by so many radians per second
  bool there = false;                          // Projectile: starts where the caster's last shot was set off (Detonate), not in its hand
  bool returns = false;                        // Projectile: turns round at the end of its range, or at a wall, and flies back into the hand through everything. It may hit everybody once more on that way
  bool vanish = false;                         // Dash: opponents can't see who does it, on the way and for World::kVanished after it
  float madness = 0;                           // whoever it hits gains this share of the full meter, see CourtDef
  Force force = Force::Auto; float wreck = 1;  // how it hits objects of the arena, and how much harder than its damage says
};
Force forceOf(const Effect&);                    // never Auto
float breaking(Force, Stuff);                    // of its damage, what an object made of that takes. 0 = it can't be broken that way
const char* nameOf(Stuff);                       // "wood", "stone", as in the arena files
// Leaping again just as the feet touch the ground chains hops, each faster than the last.
struct HopDef { float window = 0, gain = 0; int max = 0; std::string clip, land; };  // window: seconds before and after landing; gain: speed added per hop
// ---- Music. A character with a beat keeps time in steps, so that a press can be judged to the step on every PC. See song.cpp.
enum Verdict : uint8_t { Unheard = 0, Off = 1, Near = 2, Sharp = 3 };   // of a press: nobody asks, off the beat, close to it, right on it
// A song is played with the keys of the three skills: each of its notes has a moment and a key, and whoever hits it gets the effects of that key.
// It has several parts. Each one that goes well makes the next one faster and stronger, and the song can be ended with its last chord at any time.
// What the keys do belongs to the ability. The music is one of many pieces, each a file of its own in assets/songs, and nobody knows which one comes next.
struct SongDef {
  struct Note { int at = 0; uint8_t key = 0; int held = 0; uint8_t tone = 0; };   // steps after the first beat; 0..2; steps it has to be held, 0 = a tap; its pitch, 60 = middle C, for the app
  struct Sheet { int length = 0; std::vector<Note> notes; float worth = 1; };     // steps; in the order they are played; what one note counts, so that few notes do as much as many
  struct Chord { uint8_t root = 0, bass = 0; uint16_t tones = 0; bool operator==(const Chord&) const = default; };      // 0 = C .. 11 = B; a bit for each half tone above the root, bit 0 = the root itself
  struct Verse { int beats = 0; std::vector<Sheet> sheets; std::vector<Chord> chords; };    // for each hand, at each of MusicDef::tempos; one chord for each beat, for the app
  struct Piece { std::string id, name, by, band;  // by: whose it is; band: how it is accompanied, for the app
    std::vector<Verse> verses; std::vector<uint8_t> parts;      // the verses in the order they are played
    uint8_t encore = 0;                        // the verse that is played again and again after them
    uint8_t part(int n) const { return size_t(n) < parts.size() ? parts[size_t(n)] : encore; } };
  static constexpr size_t kPieces = 32;
  int lead = 0;                                // beats of warning before the first note, at least
  std::vector<Piece> pieces; std::vector<std::string> files;     // files: where they came from
  float notes = 40;                            // so many times the effects of its keys happen in a whole song, however many notes a piece has
  std::vector<Effect> keys[3];                 // for a note right on the beat. One that is only close to it does `World::kNearly` as much
  std::vector<Effect> sustain;                 // each half beat that a note is held
  std::vector<Effect> finale;                  // the last chord, for as much of the song as was played, and played well
  float spread = 0;                            // metres that the notes of the outer keys land to the left and to the right of the pointer
  float flawless = 0;                          // a whole song without a mistake takes this share off the wait
  bool exists() const { return !pieces.empty(); }
};
struct AbilityDef { std::string id, name, clip, fx; float cooldown = 1, castTime = 0, recover = 0, moveScale = 1; std::vector<Effect> effects;
  bool track = false;                          // the aim follows the mouse during the cast
  float warmup = 0;                            // cooldown at the start of a round
  HopDef hop{}; std::string icon{};             // hop: for a dash
  std::vector<Effect> raged{};                  // replaces `effects` for casts that start at full rage; empty = no difference
  bool needsRage = false;                       // only works at full rage
  int shells = 0; float reload = 0;             // Attack: the max ammo, shots before a reload of that many seconds. 0 = needs none. Items add to it, see World::ammo
  // Attack: firing heats it, and it cools once it has been left alone for `rest` seconds. burst: seconds of firing without a pause until it is too hot; cool: seconds from
  // there back to cold; seize: the same once it was too hot, and until then it doesn't fire at all.
  struct Heat { float burst = 0, rest = .5f, cool = 2, seize = 3; bool exists() const { return burst > 0; } } heat{};
  bool perShot = false;                         // each shot of a burst takes one of them, not the whole cast
  bool onRelease = false;                       // starts when the key is let go; until then the player sees where it will go and can choose
  int charges = 1;                              // can be saved up; the cooldown is what one of them takes to come back
  bool ammo = false;                            // they are the ammo of somebody whose attack needs none, such as rockets: whatever adds max ammo adds to them, see World::charges
  std::string about{};                          // a line or two for the player
  // What is given up for it: creatures of these characters or of this kind (SummonDef::kind), "any" creature, a "trap" (something lying there with this in its group) or a "card" from
  // the hand. The name of a thing asks for one of the caster's own close by. `needs` is always asked for, `early` only from somebody who doesn't wait for the cooldown. link() fills in the numbers.
  std::vector<std::string> needs{}, early{}; std::vector<int> needed{}, sooner{};
  // Dash: onto a card that hangs in the air, or down from it (see GrowDef). Again: the second press of an ability with `again`. All of them
  // take the place of the usual one when they can be done, and never wait.
  // Away: while the weapon is thrown, it is what the key does instead. That one does wait, and so does Sheathed, while the weapon is in its sheath.
  // Answer: no key does it, only a blow that was waited for (Effect::answer). Fitted: takes the place of the usual one for good, once it was built in, see HangarDef.
  enum class From : uint8_t { Anywhere, ToCard, OffCard, Again, Away, Sheathed, Answer, Fitted } from = From::Anywhere;
  float again = 0;                              // for this long after it started, the same key does the choice that is `from` "again"
  std::vector<Effect> last{};                   // replaces `effects` for the last shell in the gun; empty = no difference
  bool free() const { return from != From::Anywhere && from != From::Away && from != From::Sheathed && from != From::Fitted; }
  bool chosen() const { return from == From::Anywhere; }   // one of those the player turns through
  bool wields = false;                          // needs the weapon in hand
  bool inLeap = false;                          // AltAttack: also goes off during a leap that can be chained (HopDef), at once and without ending it
  bool forward = false;                         // goes where the nose points instead of towards the aim, see CharacterDef::flat
  float rest = 0;                               // this choice alone can't be used again for so long, while `cooldown` holds for the whole key
  float missed = 0;                             // Attack: the same after a blow that met nothing: no opponent, nothing that can be broken, and no shot that it sent back. 0 = off
  float struck = 1;                             // once it hits an opponent, its cooldown is only this share of the usual one. 1 = no difference
  float lunge = 0;                              // metres it darts ahead until its first effect, straight at an opponent it is nearly pointed at, and back a little afterwards
  // Held to gather strength and let go to strike. `effects` are for a full charge; a shorter one does less, down to `weak` of the damage, the push and the way.
  struct Charge { float full = 0, most = 0, weak = .4f, move = .6f;   // seconds until it is full, and until the arm gives way; factor on the run speed meanwhile
    std::vector<Effect> peak{};                 // replaces `effects` for a full one; empty = no difference
    bool exists() const { return full > 0; } } charge{};
  // Attack, for a fighter with eyes: what looking down the sights does. zoom: how much larger everything gets; time: seconds until the weapon is up;
  // steady: what is left of the spread; move: factor on the run speed; scope: there is a glass to look through.
  struct Sights { float zoom = 1, time = .2f, steady = .3f, move = .6f; bool scope = false; bool exists() const { return zoom > 1; } } sights{};
  std::vector<Effect> near{}, sharp{};          // replace `effects` for a press close to the beat, and right on it; empty = the beat makes no difference
  bool keepsTime() const { return !sharp.empty(); }
  SongDef song{};                               // begins once the first effect has happened
  // Calls f with every list of effects there is.
  template <class Self, class F> static void lists(Self& a, F&& f) {
    f(a.effects), f(a.raged), f(a.last), f(a.charge.peak), f(a.near), f(a.sharp);
    for (auto& key : a.song.keys) f(key);
    f(a.song.sustain), f(a.song.finale);
  }
  int found = 0;                                // not there until it is found: a weapon once, anything else up to this many, and each use takes one. 0 = always there
  bool exists() const { return !effects.empty(); }
  const std::vector<Effect>& list(bool enraged, bool lastShell = false, bool full = false, uint8_t beat = Unheard) const { return beat == Sharp && !sharp.empty() ? sharp : beat == Near && !near.empty() ? near : full && !charge.peak.empty() ? charge.peak : lastShell && !last.empty() ? last : enraged && !raged.empty() ? raged : effects; } };
// The first six are pressed by the player; every kit has Attack, Skill and Dash, the others are optional.
// AltAttack replaces Attack while the other weapon is out, SwapBack puts that weapon away after its last shot.
enum Slot { Attack = 0, Skill = 1, Dash = 2, Skill2 = 3, Skill3 = 4, Ult = 5, AltAttack = 6, SwapBack = 7, SlotCount = 8 };
constexpr int kInputSlots = 6;
enum Need { AnyCreature = -1, OneTrap = -2, OneCard = -3, OfKind = -10, OfThing = -1000 };    // in AbilityDef::needed, besides characters. From OfKind downwards: any creature of the kind OfKind - n, see SummonDef::tribe. From OfThing downwards: a thing of the kind OfThing - n
constexpr float kAtHand = 2.7f;                 // that close it has to be
constexpr int kCarried = 8;                     // abilities to be found are among the first eight choices of their slot
enum Rarity : uint8_t { None = 0, Common = 1, Rare = 2, Epic = 3, Mythic = 4 };   // of a weapon that was found
constexpr int kRarities = 4;
struct SwapDef { std::string name, clipPrefix; float speed = 1; int slot = Ult; };  // the other weapon: clips with this prefix replace the normal ones; speed: share of the run speed; slot: of the ability that takes it out. That one waits until the weapon is put away
// Rage fills with damage dealt. Once full it lasts `lasts` seconds and drains, longer while hits keep landing.
struct RageDef { float full = 0;               // damage that fills it, 0 = this character has no rage
  float calm = 4, decay = .1f;                 // a meter that isn't full yet: seconds without dealing damage before it drops, and how much per second
  float lasts = 8, refill = .3f;               // at full rage: seconds, and how much hits still count towards the meter
  float speed = 1, reload = 1;                 // at full rage: factor on the run speed, and how many times faster reloading is
  std::string clipPrefix, meter;               // clips with this prefix replace the normal ones; meter: pictures for the HUD
  bool exists() const { return full > 0; } };
// The beat a character lives by. Playing in time makes a run of notes, and a long run makes everything it does stronger.
struct MusicDef {
  // What a player can choose: how fast the songs are, and which of two versions of their notes. Harder choices do more.
  struct Speed { std::string name; float power = 1; std::vector<int> beats; };    // steps from one beat to the next, for each level
  // sharp, near: steps that a press may be off, to either side; `late` more are forgiven afterwards, as pictures and sounds arrive late.
  // An organ needs wind, and mistakes let it out: `stray` of it for a key that nothing asked for, `miss` for a note that went by. A note right on time brings `mend` back.
  // lead: beats more before the first note, to find the keys.
  struct Hand { std::string name; float power = 1; int sharp = 3, near = 6, late = 1; float miss = .07f, stray = .12f, mend = .04f; int lead = 0; };
  static constexpr int kHands = 2;             // Easy never asks for two notes at once
  std::vector<Speed> speeds; Hand hands[kHands];
  std::vector<int> tempos;                     // all the beats in `speeds`, each once
  std::vector<float> levels;                   // how strong everything is on each level. A part played well leads to the next one
  int encores = 0;                             // the last so many levels are only for encores: whoever played so well in all when the song ends goes on for up to so many more parts
  float ovation = .75f;                        // that well
  float breath = 3;                            // seconds in which no song can begin after one that ran out of wind
  float good = .5f, poor = .25f;               // the share of a part that has to be played for that, and to go on at all
  float carry = 2.5f;                          // seconds that the level lasts after a song, for the next one to start from
  int top() const { return int(levels.size()) - 1 - encores; }     // the highest level without them
  float cut = .3f;                             // the share of the wait that is left for a song that ends at once
  int jam = 14;                                // steps for which a key is stuck after a wrong note
  float calm = 4;                              // seconds without a note until the run begins to fade
  struct Stage { int run = 0; float boost = 0; }; std::vector<Stage> stages;   // from so many notes in a row on: a fraction more damage. A mistake costs one stage
  // Between the songs his own music swells: in the last `beats` of every `every` beats, blows in time do a fraction `boost` more damage.
  struct Swell { int every = 0, beats = 0; float boost = 0; } swell;
  bool exists() const { return !speeds.empty(); }
  int choices() const { return int(speeds.size()) * kHands; }
  float power(int speed, int hand) const { return speeds[size_t(speed)].power * hands[hand].power; }
  size_t tempo(int beat) const { size_t n = 0; while (n + 1 < tempos.size() && tempos[n] != beat) ++n; return n; }
  const SongDef::Sheet& sheet(const SongDef::Piece& p, int part, int hand, int beat) const { return p.verses[p.part(part)].sheets[size_t(hand) * tempos.size() + tempo(beat)]; }
  int stage(int run) const { int n = 0; while (n < int(stages.size()) && run >= stages[size_t(n)].run) ++n; return n; }
  float boost(int run) const { const int n = stage(run); return n > 0 ? stages[size_t(n - 1)].boost : 0.f; } };
struct GritDef { float share = 0, time = 0; };  // this share of the damage taken arrives late, spread over `time` seconds
// Light thrown ahead. Opponents in it get lit, one stack after the other. Lit opponents are louder, and whoever hunts by it hits them harder.
struct BeamDef { float length = 0, halfAngle = 0, hunts = 0;             // hunts: a fraction more damage per stack of Lit, up to kLitTold; not only for those with a beam
  bool dark = false; float near = 0;           // dark: sees opponents only in this light, on its cameras and closer than `near`
  float charge = 0, idle = 0, most = 0; };     // the ultimate charges by light instead of time: its cooldown runs `idle` as fast as the clock, and `charge` faster for each stack of Lit on all opponents together, up to `most`. charge 0 = by time
// A lasting effect for as long as somebody who is lit is behind its back.
struct ChasedDef { std::string what; int index = -1; float halfAngle = 0; };   // halfAngle: of what counts as behind
// A long body that follows the head on the way it took (coil.cpp). The fighter itself, with its radius, is only the head: blows, shots and blasts have to meet
// that. The body is hurt by nothing, stops the shots of opponents, and does its attack, a Touch, to every opponent it touches. It grows by eating orbs, which
// lie all over the arena and which only somebody with such a body can see. It never stands still: it goes on the way it looks and turns towards the aim, or to
// where the move keys point. Pairs of numbers are for no size at all and for the full one.
// How thick a long body is there, 1 = as thick as it gets. at: 0 behind the head .. 1 at the tip of the tail
inline float coilShape(float at) {
  const float x = std::clamp(at, 0.f, 1.f), swells = std::min(1.f, x / .3f), ends = std::clamp((1 - x) / .56f, 0.f, 1.f);
  return (.95f + .05f * swells * swells * (3 - 2 * swells)) * (.08f + .92f * std::sqrt(ends) * (.55f + .45f * ends));
}
struct CoilDef { float most = 0, start = 0;    // its full size, and that at the start of a round, in orbs
  float length[2]{4, 16}, thick[2]{.3f, .5f};  // metres; thick: from the middle of the body to its side
  float ahead[2]{0, 0}, behind[2]{0, 0};       // a long head: how far the middle line of it reaches in front of where it stands and behind that
  float head[2]{0, 0};                         // from that line to its side, at the cheeks. 0 = the `radius` of the character, which is still what it needs to get through somewhere
  float turn[2]{4, 3};                         // radians per second
  float stronger = 0;                          // the touch of a full-grown one does this fraction more damage
  float again = .5f;                           // seconds until the same opponent is hurt by it again
  float farther = 0;                           // a full-grown one drags from this fraction farther away
  float reach = 1.2f;                          // orbs this close to the middle of the head come to it
  float apart = 3;                             // metres between two orbs, more or less
  float soft = 0;                              // whatever hits the head does this fraction more damage
  float left = .5f;                            // the share of what a sprint costs that stays behind as orbs
  bool exists() const { return most > 0; }
  float at(const float (&pair)[2], float size) const { return pair[0] + (pair[1] - pair[0]) * std::clamp(size / std::max(1.f, most), 0.f, 1.f); } };
struct SummonDef { float life = 0, enter = 0; bool boss = false, flies = false;   // life above zero = a creature that others call
  std::string kind; int tribe = -1;            // what sort of creature it is, for those that ask for one; link() numbers them
  int gold = 0;                                // for whoever kills it; what lives in the camps of an arena carries some
  float hover = 0;                             // circles its target this many metres away between two blows. Such creatures share the opponents out and leave wild ones alone
  float cuts = 0;                              // while it lives, whatever its owner inflicts by chance happens that much more often
  std::vector<Effect> falls{}; };              // area bursts around it when it is killed, not when its time is over or it is given up
struct Wall { glm::vec2 center{0}, half{1}; float angle = 0; bool circle = false; bool low = false;  // circle: radius = half.x; low: blocks movement, not projectiles
  float height = 2.5f, core = 1;               // metres; core: share of `half` that is as tall as `height` (a pillar is thinner than its plinth)
  static constexpr float kTall = 1.8f;         // from here on it hides a standing fighter
  bool tall() const { return height >= kTall; }
  Stuff stuff = Stuff::None; float health = 0; // health: of each of its parts, 0 = nothing breaks it
  int parts = 1; };                            // a long one breaks piece by piece, along its longer side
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
  DamageType type = DamageType::Magical;       // of that damage. What a weapon leaves behind has the type of the shot, see link()
  bool hides = false;                          // nobody outside sees its own side inside
  float smoke = 0, sight = 0, mirror = 0;      // smoke: nobody sees through it. sight: shows opponents this close. mirror: seconds it sends shots back after going off
  bool piercing = false;                       // its sight goes through walls
  bool follows = false, pickup = false;        // follows: stays with its owner. pickup: only for somebody who has a use for it
  struct Loot { std::vector<std::string> things; std::vector<int> index; float at = 0; };
  std::vector<Loot> loot;                      // each time one of `things` is thrown out: after arming, or with a trigger once somebody who looks for such things has opened it
  float odds[kRarities]{1, 0, 0, 0};           // how likely each rarity is for the weapons among them
  float lingers = 0;                           // stays this long after it went off for the last time
  float pull = 0;                              // drags opponents inside `area` towards it, metres per second, and bends their shots. What reaches the middle is swallowed
  float veil = 0;                              // a curtain that reaches this far to either side: opponents of its owner can't see through it, everything else goes through
  bool stage = false;                          // nobody inside `area` forgets what it has seen of its owner, and the shots of its owner that return come from its edge as well, see CourtDef
  bool robes = false;                          // looks like its owner
  bool portal = false;                         // leads to the other one of its owner: whoever or whatever touches it, `half` wide and deep, comes out there on the same side and goes on the same way. Shots do, too
  // While its owner has switched it on (Fighter::vivid) it lights up what lies in front of it: opponents there are seen, and get `rate` stacks of Lit a second.
  struct Glare { float length = 0, halfAngle = 0, rate = 1; bool exists() const { return length > 0; } } glare;
  std::string better[2]; int upgrade[2]{-1, -1};  // the same out of a better material
  // A piece that its owner sends about with Input::grow. Its effects go off once it stands, and again wherever an order takes it.
  struct Orders { float range = 0, speed = 14, cooldown = 3;   // how far one goes, and seconds from its arrival to the next one
    int most = 0, rank = 0;                    // so many orders, 0 = any number; the ready one of the highest rank goes first, then the one closest to the pointer
    bool leaps = false;                        // goes over walls and people instead of through them
    std::vector<Effect> pass;                  // for each opponent it passes on the way
    bool exists() const { return range > 0; } } orders;
  std::vector<Effect> roll;                    // the shot it becomes when its owner knocks it away; with `what` it comes to rest as that thing. Rolling into another one passes the push on
};
// Chests that turn up at random places while somebody plays this character, so that there is something to find.
struct FindsDef { int start = 0, most = 0; float every = 8;               // so many at the start of a round, a new one every so many seconds while there are fewer than `most`
  struct Chest { std::string thing; int index = -1; float weight = 1; }; std::vector<Chest> chests;
  float damage[kRarities]{1, 1.2f, 1.45f, 1.75f};                       // what the rarity of a weapon does to its damage
  bool exists() const { return most > 0 && !chests.empty(); } };
// The way down from a Rift. Nothing reaches the glider before they are as low as the walls.
struct GlideDef { float height = 0, inside = .35f;       // metres; seconds between vanishing below and coming out above
  float sink = 2.3f, dive = 9, speed = 9;                // metres per second: down, down while the attack button is held, and across
  bool exists() const { return height > 0; } };
// ---- A deck. Every card is an ability with a number of its own, slot * kCarried + choice, and works while it is in the hand (Fighter::bag). Using
// it puts it away until the pile is shuffled again. The deck is put together at random at the start of the match and grows for as long as it lasts.
struct DeckDef { int start[kInputSlots]{};      // so many random cards for each slot
  int hand = 5, opening = 4, most = 24, copies = 3;   // most cards in the hand; in it at the start of a round; most in the deck; of each kind
  float every = 4;                             // seconds until the next card is drawn
  float first = 1, offer = 18, decide = 12;    // a choice of kOffered new cards: the first one this long into the round, then every so often; the marked one is taken after `decide`
  struct Card { std::string id; int code = -1; float weight = 1; }; std::vector<Card> cards;
  std::string art;                             // for the HUD: the folder with a picture of each card, named after its ability, and of the back
  bool exists() const { return !cards.empty(); }
  const Card* card(int code) const { for (const Card& c : cards) if (c.code == code) return &c; return nullptr; } };
// Somebody whose player looks out of its eyes. Its weapons are aimed up and down as well: a shot starts at eye level and rises or falls, goes over
// what is lower and into the ground, and may hit a head. Everybody else's shots stay at one height and hit whatever they pass.
struct EyesDef { float height = 0; bool exists() const { return height > 0; } };     // metres above the ground
constexpr int kOffered = 3;
constexpr uint8_t kNoCard = 255;
// The attack's shots can be stopped in mid-air, where they grow into a thing to stand on. Another one that grows close to it makes it a storey higher.
struct GrowDef { std::string thing; int kind = -1;
  float cooldown = 6, sooner = 2.5f, stack = 1.8f; int most = 3;      // sooner: seconds after which another one can grow onto one that hangs; stack: this close; most: storeys
  float reach = 5, near = 1.5f;                        // jumped onto from this far away, with the mouse this close to it or running towards it
  float stronger = .3f, farther = 1;                   // for each storey more the leap down from it hits harder (a fraction) and goes farther (metres)
  bool exists() const { return !thing.empty(); } };
// What items and refits change.
struct Stats { float health = 0, regen = 0;    // health points, and points per second
  float vigor = 0;                             // a fraction more of the full health, with `health` counted in
  // All others are fractions: .1 = a tenth more, or less of what is bad.
  float speed = 0, damage[kDamageTypes]{}, resist[kDamageTypes]{}, leech[kDamageTypes]{};   // leech: of the damage dealt comes back as health
  float rate = 0;                              // attacks and reloads faster
  float ammo = 0;                              // more shots before a reload
  float cooldown = 0, dash = 0, items = 0;     // shorter waits: for skills and the ultimate, for the dash, for items
  float effects = 0;                           // lasting effects it puts on anybody last longer
  float abilities = 0;                         // what its abilities leave behind lasts longer: things, fire, creatures, forms, shields
  float size = 0, range = 0;                   // its abilities are larger, and reach farther. Not the weapon, and the dash only if an item is bound to it, see Extent
  float tough = 0;                             // lasting effects of opponents end sooner
  float mend = 0;                              // heals for more
  float monsters = 0;                          // more damage to monsters, see Fighter::monster
  float bound[kDamageTypes]{.8f, .8f};         // the most that `resist` can come to. Not from a file, and not added up
};
// ---- A ship that is rebuilt in the middle of the fight (hangar.cpp). Its Refit takes it out of the world: nobody sees or hurts it there. It has `choose` seconds to
// take one of kOffered refits, then `place` seconds to say where it comes back, and that place shows for `arrive` seconds before it is there.
constexpr int kRefits = 20;
struct RefitDef { std::string id, name, about, icon;
  int most = 1;                                // can be built in so many times
  float weight = 1;                            // how often it is offered
  Stats stats;                                 // each time it is built in
  int slot = 0;                                // the Slot that all of the following is for, 0 = the attack
  Stats gift;                                  // for that ability alone, as for an item that is bound to one
  int count = 0; float fan = 0, seek = 0;      // its shots: so many more at once, and spread that much wider; at least this Effect::seek
  std::string use; int pick = 0; };            // the choice of that key which it puts in the place of the one before, by its id. `most` has to be 1. 0 = none
struct HangarDef { float choose = 5, place = 4, arrive = .8f;
  float reach = 6;                             // metres from where it left to where it can come back at most
  float charge = 0;                            // seconds that a point of damage dealt takes off the wait for the next refit
  bool keeps = true;                           // what was built in stays for the match, not only for the round
  std::vector<RefitDef> refits;
  bool exists() const { return !refits.empty(); } };
// ---- A swarm (swarm.cpp): somebody with several bodies, of which the player flies one. That one is the Fighter itself, the others have seats of their own as
// creatures of its character `fly`, and to take over another one the two change places. Each body has a health of its own. Whatever a body loses its owner loses as
// well, but never more than was left of that body. Without any body it is nowhere (Bay::Gone) until the next one hatches.
struct SwarmDef { std::string fly; int index = -1;
  int most = 5, start = 3;                     // bodies at once, and at the start of a round, with the one that is flown
  float body = .3f;                            // the health of each, as a share of the full health of its owner
  float hard = .5f;                            // a fraction less damage taken by all of them during a Frenzy
  float sight = 9;                             // the player sees what is this close to any of them, unless a tall wall is in the way
  float hunts = 14;                            // and that far each of them goes for somebody during a Frenzy
  float reach = 8;                             // metres from where the last one fell to where a new one can hatch
  float apart = 1.7f;                          // this far around the player they start, fly along, and gather when they are called
  float joins = 1.4f, loses = 4;               // one that is this close to the player comes along, until it is so far away
  // A Slip: for `slow` seconds the player sees the world `slows` times slower than it is while its body moves on as usual, and then so much faster until the two are
  // together again. That is only a picture. In the world it moves for World::slipTime(), can neither be hurt nor do anything else, and opponents see no more than a cloud
  // as far around as it can have got.
  float slows = 5, slow = 1, quick = 1.15f;    // quick: factor on how fast it moves meanwhile
  // Dread: a lasting effect that grows on each opponent by itself, and every blow of a body does `worse` more for each stack its victim has. A blow that comes as a
  // surprise adds `startle` stacks before it lands, twice as many if the body bursts: the victim has seen that body for less than `unseen` seconds, or the player has
  // taken it over since then. Bodies within `near` that the victim can see add `crowd` stacks a second for each but the first, and none wears off meanwhile.
  std::string dread; int dreadIndex = -1; float worse = 0, near = 3.5f, crowd = .4f, unseen = 1; int startle = 2;
  bool exists() const { return !fly.empty(); } };
// ---- Somebody who plays with time (clock.cpp). While one is in the fight the world keeps its last seconds: a copy now and then, and every press since. That is
// enough to go back, change something and let the same presses lead to another present.
struct ClockDef { std::string counter; int index = -1;      // the lasting effect that its shots leave on opponents
  float faster = 0, most = 0;                  // each stack of it, on all opponents together, makes its abilities, attacks, dash and ultimate this fraction faster, up to `most`
  float heavier = 0;                           // and each one on whoever its weapon hits makes that hit this fraction heavier
  float back = 5;                              // seconds that the window leads back, and that it stays open
  float wide = 2.6f;                           // metres
  float then = 1;                              // factor on the damage it does in the past
  float doubled = .6f;                         // the same for its second self while it is two
  // The one from the future: `share` of the usual damage. Once it has left, the way back to where it came from is open for `due` seconds, metres around it that count as in it: `door`. Going in
  // means to repeat every move: whoever is more than `leash` metres off the track, or doesn't shoot when it did, loses `lapse` of the full health for every half second of that. Not going at all costs `price`.
  // The first `wait` seconds in there nothing moves yet, so that there is time to see what is coming.
  float share = .7f, due = 6, door = .9f, wait = 1.5f, leash = 1.5f, lapse = .045f, price = .3f;
  float worn = .4f;                            // what a blow does to either of these two, as a share of what it would do to anybody else
  float rehearsed = .8f;                       // share of the usual damage of the self that does what was planned
  // The bubble goes wherever its owner goes: how many metres a second it grows while the key is held, up to how many,
  // and the share of their speed that is left to opponents who walk in it.
  float grows = 2.1f, widest = 7.5f, drag = .5f;
  bool exists() const { return !counter.empty(); } };
// ---- Somebody nobody should look at (court.cpp). Opponents who see it and look its way gain madness, from 0 to 1, and lose it again once they look elsewhere. From acts[0] on they see copies
// of it that aren't there, from acts[1] on it flickers, and once the meter is full the mask comes off: nothing that the screen tells them is true any more, until they are saner again.
struct CourtDef { float grows = 0;             // a second, as a share of the full meter
  float fades = .04f, after = 1.2f;            // the same for what is lost, that many seconds after they looked away
  float wide = .38f, far = 14;                 // how far beside it they still look at it (radians, to either side), and from how far away it counts
  float acts[2]{.3f, .6f}, sane = .75f;        // the third one begins at 1 and lasts until the meter is below `sane`
  float weak = .3f;                            // a fraction more magical damage with a full meter, and as much less as there is less in it
  int copies[3]{2, 3, 4}; float apart = 2.2f;  // in each act, and metres from one to the next; in the third they stand around whoever sees them. That is what bots fall for: a player's screen lets them wander, see Game::wander
  float choose = 4;                            // seconds that the list of a Script stays open
  std::string script; int index = -1;          // the lasting effect that shows it on whoever got one
  std::string madness; int gauge = -1;         // the one that shows the meter: a stack for every hundredth of it
  int chorus = 2;                              // so many shots come from the edge of a stage with each attack
  bool exists() const { return grows > 0; } };
// ---- A clapper on a chain (bell.cpp). It hangs on its owner and trails behind the pointer, and nothing but its speed decides what a hit does. Speeds in metres per second.
enum class Clapper : uint8_t { Held, Loose, Home, Sinking, Moored };      // on its chain; thrown, or lying where it came to rest; on its way back to its owner, through walls; on its way to where it will be stuck; stuck, with its owner swinging around it
struct BellDef { float chain = 0, reeled = 1.5f;     // metres from its owner, and the same while the attack key is held
  float radius = .4f;
  float pull = 17, drag = 1.3f;                // how hard the arm pulls it along, metres per second and second, and the share of its speed that it loses every second
  float slow = 4, full = 16, most = 23;        // a touch below `slow` does next to nothing, from `full` on all of the damage, and it is never faster than `most`
  float keeps = .45f, wall = .15f;             // the share of its speed left after it has hit somebody, and after a wall
  float again = .45f;                          // seconds until the same opponent can be hurt by it again
  float glide = 22;                            // how soon its owner slows down again after being faster than they can run, metres per second and second
  float louder = .3f, holds = .7f;             // during a Toll: a fraction more damage for each hit at full speed before; `keeps` after such a one
  bool exists() const { return chain > 0; }
  float share(float speed) const { const float x = std::clamp((speed - slow) / std::max(.1f, full - slow), 0.f, 1.f); return .04f + .96f * x * (.35f + .65f * x); } };      // of the damage, at this speed
struct CharacterDef { std::string id, name, model; float modelScale = 1, modelYaw = 0, health = 100, speed = 5, radius = .45f;
  glm::vec3 color{1}; AbilityDef abilities[SlotCount]; SwapDef swap; RageDef rage; GritDef grit;
  std::vector<std::pair<std::string,std::string>> clips;  // role (idle, run, hit, death...) -> clip name in the model
  std::vector<AbilityDef> more[kInputSlots];   // further choices for a slot. The player turns through them
  std::vector<ThingDef> things; BeamDef beam; ChasedDef chased; SummonDef summon; FindsDef finds; DeckDef deck; GrowDef grow; GlideDef glide; CoilDef coil; HangarDef hangar; SwarmDef swarm; ClockDef clock; CourtDef court; BellDef bell;
  bool wings = false;                          // low walls are no obstacle
  bool flat = false;                           // its player sees the world from the side, as a flat picture. It looks right, up, left or down and nowhere in between, and only Input::turn turns it, a quarter at a time
  EyesDef eyes; float tall = 1.8f;             // tall: metres, for shots that can miss above it
  MusicDef music;
  int pack = 1;                                // this many creatures at once, not counting a boss
  std::vector<LastingDef> lasting;             // its own lasting effects
  bool loads() const { for (int i = 0; i < choices(0); ++i) if (ability(0, i).shells > 0) return true; return rockets() >= 0; }    // has something that needs ammo
  int rockets() const { for (int s = 0; s < kInputSlots; ++s) if (abilities[s].ammo) return s; return -1; }      // the Slot of AbilityDef::ammo, -1 = none
  bool blind = false;                          // sees no opponents and nothing of theirs, only the noise they make (see Noise)
  float bonus[kDamageTypes]{}, resist[kDamageTypes]{}, leech[kDamageTypes]{};   // by DamageType: a fraction more damage dealt, less taken, and how much of the damage dealt comes back as health
  // The weapon can be put away, and is at the start of a round. Abilities say when it goes in and comes out (Effect::blade).
  struct Sheath { bool there = false; float speed = 0; bool exists() const { return there; } } sheath;   // speed: a fraction faster while it is in there
  bool hidden = false;                         // can't be chosen: a creature, or another form of somebody
  float girth = 0;                             // for walls, where it isn't the radius
  float width() const { return girth > 0 ? girth : radius; }
  int choices(int slot) const { return slot < kInputSlots ? 1 + int(more[slot].size()) : 1; }
  const AbilityDef& ability(int slot, int pick) const { return pick <= 0 || slot >= kInputSlots || size_t(pick) > more[slot].size() ? abilities[slot] : more[slot][size_t(pick - 1)]; } };
// ---- Items. Bought in the shop before a round, kept for the match. An item changes numbers (Stats) and may have one power: either the player
// sets it off with a key (When::Key), or something that happens does. Every power has a cooldown.
constexpr int kMostAmmo = 250;                   // fits Fighter::magazine
constexpr float kMostExtent = 3;                 // no ability gets larger than this many times its usual size, or reaches farther
constexpr int kItems = 6, kItemKeys = 3, kTiers = 4, kItemGroups = 3, kChoices = 4, kBoons = 12;     // an owner can carry this many, and this many of them with a key; a draft offers kChoices
constexpr int kFused = kTiers + 1, kFusions = 16;   // the tier that can't be bought, see FuseDef; the most items it can have
// Some items have a rule of their own, written in items.cpp. What TrickDef's numbers mean depends on it; Fighter::itemTally and the others next to it are what it remembers.
enum class Trick : uint8_t { None,
  Count,       // every `most`th attack deals `amount` more damage
  Ledger,      // each round won adds its `stats` once more, up to `most` times; stays for the match
  Late,        // attacks happen again `time` seconds later where they were made, with `amount` of the damage
  Ruin,        // its `stats` count for the share of health that is missing
  Root,        // its `stats` count after `time` seconds without moving
  Kettle,      // keeps `amount` of the damage taken, up to `most`. The key lets it out, as the damage of its effects
  Lantern,     // the key leaves a light; within `time` seconds it leads back there, and gives back `amount` of the health lost since
  Coat,        // the key turns it: `stats` on one side, `other` on the other
  Coin,        // an ability is ready again at once, with a chance of `amount`. Not the ultimate
  Moths,       // up to `most` moths, one more every `time` seconds. They fly at opponents closer than `range`, each with its effects
  Mirror,      // the key changes places with the opponent closest to the aim, within `range`
  Thread,      // the key ties that opponent to its owner for `time` seconds: gets `amount` of the damage the owner takes, and is pulled back beyond `most` metres
  Mark,        // every hit of the weapon that deals physical damage leaves what `apply` says
  Scars,       // the share of health that is missing counts as resistance to magical damage, up to `most`
  Double,      // the key adds `amount` times the stacks of every harmful effect on the opponent closest to the aim, within `range`, and at least one. No effect gets more than it can have
  Streak,      // its `stats` count once for each shot in a row that hit an opponent, up to `most` times. One that hits nothing leaves the share `start` of them. For weapons that need ammo
  Arsenal,     // each time its power goes off its `stats` count for `time` seconds, and every shot of the weapon does `amount` more, as magical damage
  Expose,      // whoever its owner does magical damage to, in whatever way, gets what `apply` says. Its power (When::Own) says how long until the next one; everybody who is struck in the same step gets it
  Giant,       // every bullet of the weapon that hits does `amount` of the opponent's full health more, but all pellets of one shot together no more than `most` bullets. For weapons that need ammo
  Egg,         // worth `start` of its price, and `amount` gold more for each second of a round. Hatching it, with the key within `time` seconds or by selling it, pays that and
               // gives one of ShopDef::boons for every `most` gold it has gained. It is used up by that. Nothing for a draft, where there is no gold
  Hex,         // the key puts what `apply` says on the opponent closest to the aim, within `range`
  Reaper,      // each opponent its owner takes down adds its `stats` once more, up to `most` times; stays for the match
  Hour,        // the key also makes all abilities but the ultimate ready again
  // Those of the fused items. Some of them put a thing into the world: `relic`, one of the character "relics", see relics.cpp. `does` is what its blow carries.
  Storm,       // its power hangs a cloud over whoever was hit. It drifts after the closest opponent within `range` and strikes below itself, every `every` seconds at most. Each further hit of the weapon keeps it there and makes it `amount` wider, up to `most` times as wide
  Bell,        // its power counts down `time` seconds over whoever was hit. Then they take `amount` of all damage its owner did to them meanwhile once more; if that kills them, so does everybody within `range`
  Twin,        // a dash leaves a copy of its owner, which makes every attack of the weapon as well, at the same aim, with `amount` of the damage. For a blow it jumps up to `range` metres. The key changes places with it
  Bank,        // shots of the weapon come off walls `most` times, towards the closest opponent within `range`, each time with `amount` more damage
  Ghost,       // a blow that kills turns its owner into a ghost for `time` seconds, with its `stats`. Nothing hurts a ghost. Dealing `amount` damage brings it back with the `share` of its power, otherwise it dies
  Ring,        // the key raises the relic around its owner
  Tree,        // the key plants the relic, up to `start` metres away: gives its own side within `range` back `amount` health per second, and lays hold of the closest opponent there every `every` seconds
  Walk,        // the key takes its owner out of the world for `time` seconds, with its `stats`: not seen, not hurt, through walls, but without hands. Coming back, by itself or with the key, strikes everybody it has walked through
  Eclipse,     // its power hangs the relic over whoever was hit. Opponents below get what `apply` says every `every` seconds; once that has frozen somebody, the next blow they take shatters the ice
  Debt,        // the key keeps all waits but that of the ultimate below `every` seconds, for `time` seconds. Then all of them last `amount` seconds
  Dice,        // every skill rolls a die. 1: waits `amount` longer, 2 and 3: the first effect of its power, 4: the second, 5: the third, 6: is ready again and done once more
  Doll };      // the key puts a doll of the opponent closest to the aim there, within `range`. They take `amount` of the damage it gets
struct TrickDef { Trick kind = Trick::None; float amount = 0, time = 0, most = 0, range = 0, start = 0, every = 1; Stats stats, other; std::vector<Apply> apply;
  std::string relic; int thing = -1; Effect does; };            // thing: `relic` among the things of ShopDef::relics
// What sets a power off. Hit: any blow lands, Blow: one of the weapon, Spell: one of an ability or a creature. Hurt: takes a blow. Low: falls
// below `share` of its health. Fatal: would have died, and stands with `share` of its health instead. Cast: uses a skill or the ultimate. Start: of a round.
enum class When : uint8_t { Never, Key, Hit, Blow, Spell, Hurt, Low, Fatal, Cast, Dash, Start, Own };   // Own: the trick of the item does
struct PowerDef { When when = When::Never; float cooldown = 10, share = 0;
  std::vector<Effect> effects;                 // done by the owner, all at once
  bool strikes = false; Effect strike;         // for whoever was hit, or who hit the owner; with a radius also for everybody around them
  bool stunned = false;                        // the key works while its owner is stunned
  // When a bot presses the key: an opponent is closer than `range`, farther away, the bot is badly hurt, or something holds it.
  enum class Bot : uint8_t { Near, Far, Hurt, Held } bot = Bot::Near; float range = 5;
  bool exists() const { return when != When::Never; } };
// What somebody has to do, while carrying everything that an item is fused from, before it can be. All of it counts opponents, not what lives in the arena or was called by somebody.
enum class Quest : uint8_t { None,
  Harm,        // damage dealt, in any way
  Weapon,      // damage dealt with the weapon
  Magic,       // magical damage dealt
  Taken,       // damage taken
  Healed,      // health that came back, in any way
  Kills,       // opponents taken down
  Ambush,      // hits within `range` seconds of a dash, one for each dash
  Far,         // shots and blows of the weapon that hit from `range` metres away or more
  Saved,       // times that an item kept its owner alive
  Walk,        // metres on foot
  Stuns,       // opponents stunned
  Casts,       // skills and ultimates used
  Stacks };    // stacks of the lasting effect `what` put on opponents
struct FuseDef { std::vector<std::string> from; std::vector<int> parts;     // the items it takes; all of them are gone afterwards
  Quest quest = Quest::None; float amount = 1, range = 0; std::string what, about; int index = -1;      // about: the quest in words; index: of `what` among the lasting effects
  int place = -1;                              // in Fighter::quests
  bool exists() const { return !parts.empty(); } };
struct ItemDef { std::string id, name, icon, about, best; int tier = 1, group = 0;    // group: 0 weapon, 1 body, 2 abilities
  std::string from; int part = -1;             // made out of this item of a lower tier, which then counts towards the price
  Stats stats; PowerDef power; TrickDef trick; FuseDef fuse;      // fuse: only for those of tier kFused
  // An item that is bound to one ability of whoever buys it, see Fighter::imbued. `gift` counts for that one alone (its damage, leech, cooldown, effects and abilities),
  // and a power that goes off with "cast" or "ability_hit" only does so with it.
  bool imbue = false; Stats gift;
  bool twice = false; };                         // the ability it is bound to is done once more right afterwards. Only for those that gain something from that
struct Boon { Stats stats; float odds = 1; };      // what somebody gets for the rest of the match; how likely, compared to the others
struct ShopDef { int price[kTiers]{500, 1250, 2500, 4500};
  std::vector<Boon> boons;                     // what may hatch from an egg
  int start = 1000, round = 1500, more = 500, most = 3000, lost = 300;   // gold for the first round; for the second, so much more for each after it, and never more than that; for whoever lost the last one
  float back = .6f, seconds = 40;              // what an old item sells for; how long the shop stays open between two players, before the first round half as long again
  // The draft, for matches without gold: before each round everybody gets kChoices items of the same tier to choose one from.
  std::vector<int> draftTiers{1, 2, 3, 3, 4}; float draftSeconds = 25;   // of each round, the last one for all after it; how long there is to choose between two players, before the first round half as long again
  std::vector<ItemDef> items; std::vector<LastingDef> lasting;
  std::vector<int> fused;                      // all that can be fused
  int relics = -1;                             // the character that the things of items belong to
  int value(int item) const;                   // what it costs, or what everything it is fused from does
  int find(const std::string& id) const { for (size_t i = 0; i < items.size(); ++i) if (items[i].id == id) return int(i); return -1; } };
bool loadShop(const std::string& path, ShopDef&, std::string& error);
bool link(ShopDef&, const std::vector<CharacterDef>&, std::string& error);
std::vector<LastingDef> lastingOf(const std::vector<CharacterDef>&, const ShopDef&);   // those of the characters, then those of the items
// In a fight Input::order may be kGoThere, to where the aim is, or kHelpMe, which only teammates notice.
// Input::order: an item to buy, one to sell, or done with shopping. In a draft: the item to take, or done, which takes whatever suits the fighter, or not done, which takes nothing (only once all places are full). Counts when it changes, so it may be sent for several steps.
constexpr uint8_t kImbue = 201, kSell = 240, kDone = 250, kNotDone = 251, kGoThere = 252, kHelpMe = 253; constexpr int kMostItems = 200;
inline uint8_t buying(int item) { return uint8_t(item + 1); }
inline uint8_t selling(int place) { return uint8_t(kSell + place); }
inline uint8_t imbuing(int place, int slot) { return uint8_t(kImbue + place * (kInputSlots - 1) + slot - 1); }      // binds what is in this place to the ability of this slot, any but the attack
enum class Deal : uint8_t { Fine, Closed, Owned, Poor, Full, Keys, Useless, Parts, Quest };       // why something can't be bought: not on sale, no gold, no room, no key left, no ability it could be bound to; or why it can't be fused: something is missing, the quest isn't done

struct PropDef { std::string model; glm::vec3 pos{0}; float yaw = 0; glm::vec3 scale{1}; bool shadow = true, thin = false; float reach = 0;
  Stuff stuff = Stuff::None; float health = 0, size = .3f;   // for what stands around without being in anybody's way: health above zero = it can be broken, size: its radius
  std::vector<int> on; };                      // on: the walls that it is the picture of, or that hold it up; thin: lets you see a fighter behind it; reach: not drawn from farther away than this many metres, 0 = always
// How a place is lit and what lies on its ground. Only for the eye.
struct LookDef { glm::vec3 sunDir{.62f, -.80f, .30f}, sunColor{7.6f, 5.8f, 3.7f}, skyTint{.93f, .97f, 1.03f}, fogColor{.045f, .06f, .095f};
  float ambient = .6f, canopy = .8f, fogDensity = .006f, exposure = 1, mist = 0, shafts = 0, lake = -1000;
  std::string cover; glm::vec2 coverHalf{0}; std::string chart; };  // a picture of the whole ground: red moss, green water, blue mist, alpha open sky
struct LightDef { glm::vec3 pos{0}, color{1}; float radius = 6; bool flicker = false; int of = -1; };      // of: the prop it belongs to, and goes out with
inline bool isFire(const LightDef& l) { return l.flicker && l.radius >= 6; }   // a brazier; smaller lights that flicker are candles
// Something worth having in the open middle of an arena: when it comes for the first time in a round, and how often after that.
struct PrizeDef { glm::vec2 pos{0}; float radius = 0, height = 1.2f, first = 25, every = 45; int gold = 400; bool exists() const { return radius > 0; } };   // height: of where it is seen, metres
// Crates to break, see crates.cpp: so many when a round begins, and a new one every so many seconds while there are fewer than `most`.
struct CratesDef { int start = 0, most = 0; float every = 5; bool exists() const { return most > 0; } };
struct ArenaDef { std::string title;         // the name people read
  std::string name, environment; LookDef look; glm::vec2 half{14,10}; std::vector<Wall> walls; std::vector<PropDef> props;
  // Where groups of creatures live that belong to nobody, see World::camps(). `who` are ids of characters, `index` their places once a world is made.
  struct Camp { glm::vec2 pos{0}; std::vector<std::string> who; std::vector<int> index; }; std::vector<Camp> camps; PrizeDef prize; CratesDef crates;
  std::vector<LightDef> lights; std::vector<glm::vec2> spawns;           // where the two of a duel start, or two teams; see World::places() for more
  float knell = 0;                             // on a large arena: a bell shows everybody where the others are, every so many seconds of a round. 0 = never
  float limit = 90;                            // seconds of a round until nothing is left of the safe area
  float stride = 0; };                         // and whoever has been out of the fight for a while runs this fraction faster
// Which walls of an arena are near a place: the arena in squares, each with the walls that touch it, in their order.
struct WallMap {
  static constexpr float kCell = 4;
  static constexpr size_t kMost = 1024;        // walls; without a map all of them are asked
  int across = 0, down = 0;
  glm::vec2 corner{0};
  std::vector<uint32_t> from;                  // where the list of each square begins, and the end of the last one
  std::vector<uint16_t> list;
  void build(const ArenaDef&);
  bool exists() const { return across > 0; }
};
bool loadCharacter(const std::string& path, CharacterDef&, std::string& error);
bool loadArena(const std::string& path, ArenaDef&, std::string& error);
// Fills in Effect::index and its like once all characters are known. False if somebody asks for a thing or a character that isn't there.
bool link(std::vector<CharacterDef>&, std::string& error);

constexpr uint8_t kEndSong = 255;
struct Input { glm::vec2 move{0}; glm::vec2 aim{0,1}; bool hold[SlotCount]{}; int turn = 0; bool grow = false, draft = false; bool use[kItemKeys]{}; uint8_t order = 0;
  float rise = 0; bool sights = false; uint8_t refit = 0, tune = 0; };  // refit: in the hangar, 1 to kOffered for the refit that the pointer is on; the attack takes it.
  // tune: for a character with music, 1 + speed * kHands + hand to choose those, kEndSong to end the song it plays
  // for a fighter with eyes: how steeply it looks up (metres for each metre forward), and whether it looks down the sights. `grow` loads its weapon  // aim = world point under the mouse; turn: next (1) or previous (-1) choice, of the held slot that has any, or else of the attack; draft: held to choose among the new cards, taken when it is let go; use: keys of the items; order: see buying()
enum class Bay : uint8_t { Out, Choosing, Placing, Arriving, Gone, Later, Then, Planning };    // of a fighter with a hangar: in the world, choosing a refit, choosing a place, on the way there. Gone: a swarm of which nothing is left just now. Later: anybody who was thrown ahead in time and isn't there until then. Then: gone through the window, see World::then(). Planning: out of the world as well, and moves about to show what its second self is going to do
enum class BotLevel : uint8_t { Easy, Normal, Hard, Brutal };  // how well a bot plays, see kHabits in bot.cpp
enum class Brain : uint8_t { Human, Dummy, Bot, Creature }; // Dummy stands and respawns; Bot moves, dodges and fights; a Creature serves its owner and isn't there (Act::Dead) until it is called. Without an owner it is wild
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
  float charging = 0, charged = 0;             // seconds the charge has been held, 0 = none; how full it was for the current cast, 0..1
  int8_t chargeSlot = -1;                      // the key that is held for it
  float guard = 0, guardReach = 0, guardAngle = 0, ward = 0, wardReach = 0;   // seconds the weapon sends shots back; the ward does the same all around
  float rack[kInputSlots][kCarried]{};         // seconds until each choice can be used again, see AbilityDef::rest
  float again[kInputSlots]{};                  // seconds left for the second press, see AbilityDef::again
  bool castLast = false;                       // the current cast began with the last shell
  float rooted = 0;                            // follows from `lasting` as well
  float rise = 0, castRise = 0;                // how steeply it looks up, and did when the current cast began, see EyesDef
  float sights = 0;                            // 0..1, how far the weapon is up at the eye
  float bore = 0, boreLeft = 1;                // seconds its shots go through walls, see Effect::bore
  int pulse = 0;                               // steps since the beat last changed its pace, for a character with music: a beat falls on every World::beat()th
  int beat = 0;                                // steps from one beat to the next, 0 = not begun yet
  uint8_t speed = 1, touch = 0;                // what the player chose: of MusicDef::speeds and hands
  uint8_t level = 0; float carry = 0;          // of MusicDef::levels, and seconds it lasts between two songs
  int run = 0; float calm = 0;                 // notes in a row, and seconds since the last one
  uint8_t castBeat = Unheard;                  // how well the current cast was in time
  // The song it plays: the Slot, or -1; the choice of that key and the part; steps since the first beat of that part, below zero while it leads in, and its pace.
  int8_t songSlot = -1; uint8_t songPick = 0, songPart = 0; int songAt = 0, songBeat = 0;
  uint8_t songPiece = 0; uint32_t heard[kInputSlots]{};       // which piece it is; a bit for each one that came lately, so that all come before any comes again
  float bellows = 0;                           // 0..1, what is left in the organ. At nothing the song breaks down
  uint64_t songDone = 0;                       // a bit for each note of the part that is over, hit or not
  int songSharp = 0, songNear = 0, songWrong = 0;   // in this part: notes right on the beat, close to it, and mistakes
  int songFaults = 0; float songGood = 0;      // of the parts before: mistakes, and how well each went, added up
  bool songChord = false;                      // the last chord has sounded
  uint8_t songs = 0;                           // counts them, for the bots
  uint8_t sustained[3]{}, jammed[3]{};         // for each key: the note it holds + 1; steps for which it is stuck
  uint8_t hush = 0;                            // steps after a song in which its keys do nothing, so that a late press doesn't begin another one
  bool playing() const { return songSlot >= 0; }
  bool sheathed = false; float answer = 0;     // the weapon is in its sheath; seconds in which a blow is answered
  int hops = 0; float air = 0; bool hopMissed = false;    // chained hops so far, seconds until the feet touch the ground, pressed too early
  float rage = 0; bool enraged = false, castRaged = false; // rage 0..1; enraged from the moment it is full until it is empty; castRaged: the current cast started enraged
  int shells = 0; float reload = 0, reloadFor = 0;         // shots left in the gun; seconds until it is loaded again, 0 = not reloading, and how long that takes in all
  float heat = 0; bool seized = false;                     // how hot its guns are, 0..1, and that they were too hot and have to cool down first, see AbilityDef::Heat
  float wound = 0;                                         // delayed damage still to come
  std::vector<Status> lasting;                             // the lasting effects on it, oldest first
  int owner = -1; float life = 0, entering = 0;            // creatures: whose they are, seconds left, seconds until they can act
  int8_t camp = -1;                                        // wild creatures: the place in ArenaDef::camps where they live
  bool wild() const { return camp >= 0; }                  // against everybody. A creature too, but with no owner: look at that before using `owner`
  int self = 0; float form = 0; float rest[SlotCount]{};   // the character chosen for the match; seconds left in another form, 0 = no limit; cooldowns of the form it isn't in
  uint8_t pick[kInputSlots]{}; uint8_t castPick = 0;       // the choice for each slot, and the one the current cast began with
  uint8_t magazine[8]{};                                   // what is left in the weapons that aren't in hand
  uint8_t bag[kInputSlots][kCarried]{};                    // what was found in this round: of the attack the Rarity of each weapon, of the others how many are left
  // A long body: how many orbs it is worth, the way the head took with the newest point first, kLink apart, whether it sprints, how much of an orb the sprint
  // has cost since the last one it left, seconds until it breaks things again, and until each fighter can be hurt by it again: until then it doesn't hold them up either.
  float bulk = 0; std::vector<glm::vec2> trail; bool sprinting = false; float spilt = 0, grind = 0; std::vector<float> stung;
  // Seconds for which its head is still shut, and its storm still blows, and where to; how long that has pressed each fighter against something.
  float hood = 0, storm = 0; glm::vec2 wind{0}; std::vector<float> scoured;
  static constexpr float kLink = .25f;
  int through = 0;                                         // the portal it came out of and still stands in, an id, 0 = none
  float height = 0, rift = 0;                              // metres above the ground on the way down from a rift; seconds until it lets go of the fighter
  static constexpr float kHigh = 2.6f;                     // above this nothing reaches the glider
  bool gliding() const { return height > 0; }
  // The hangar: where in it, seconds left there, the refits to choose from (places in HangarDef::refits, kNoCard = none) and the marked one of them, where it
  // will come back, and how many times each refit is built in.
  Bay bay = Bay::Out; float bayTime = 0; uint8_t refits[kOffered]{kNoCard, kNoCard, kNoCard}, refit = 0; glm::vec2 landing{0}; uint8_t fitted[kRefits]{};
  uint8_t nose = 0;                            // of a flat one: where it points, in quarter turns from the right over the top
  glm::vec2 ahead() const { constexpr float kX[] = {1, 0, -1, 0}, kY[] = {0, -1, 0, 1}; return {kX[nose & 3], kY[nose & 3]}; }
  // Another self of `owner`: 1 = the second one or the one from the future, 2 = the one who went through the window.
  uint8_t twin = 0;
  bool aloft() const { return height > 0 || rift > 0 || bay != Bay::Out; }     // not on the ground, or not in the world at all
  // One body of a swarm, see SwarmDef. fly: the seat of one that its owner doesn't fly just now; body: what is left of the one that is flown, for the others that is
  // `health`; spent: it went up in its own blast; told: it has been sent to its `post` since the last Post began. along: it moves with the one that is flown;
  // kept: it was sent to where it is, and doesn't come along before the player has been somewhere else. All others stay where they are, which is their `post` then.
  bool fly = false, spent = false, told = false, along = false, kept = false, charted = false; float body = 0; glm::vec2 post{0};
  // charted: it sends them out on the whole map.
  float posting = 0, frenzy = 0;                           // seconds left to send them to their places, and of the hunt
  float slip = 0, slipFor = 0; glm::vec2 slipFrom{0};      // seconds left of a slip, how long it takes in all, and where it began
  float fresh = 0; std::vector<float> noticed;             // seconds for which nobody expects anything from the body just taken over; how long each fighter has had this body in view
  float pounce = 0;                                        // seconds after a slip for which its next blow is a surprise, even for somebody who has just had one
  float crowd = 0, startled = 0;                           // of a swarm's victim: how much of the next stack of dread is there, and seconds until it can be taken by surprise again
  // Somebody with a clock. split: seconds until it has to choose between its two selves, and the line that they mirror each other on. loan: seconds that the one from the future, or the one
  // that does what was `planned`, stays. planning: seconds left to show it. track: what one of them did or is to do, step by step. debt: seconds left to go in at `door`, or as long as it is in there;
  // recall: steps of the track that it has repeated, -1 = not in there. strayed: of these, how many it was off the track since the last half second was judged; tried: seconds since it shot as it should; well: half seconds it did well.
  float split = 0, loan = 0, planning = 0, debt = 0; glm::vec2 axis{0, 1}, door{0}; bool planned = false; int recall = -1, strayed = 0, well = 0; float tried = 100, poise = 0;      // poise: seconds until the first step of the track is due
  struct Mark { glm::vec2 pos{0}, aim{0}, move{0}; uint8_t keys = 0; static constexpr uint8_t kShoot = 1, kDash = 2, kShot = 4; };      // kShot: a shot came of it
  std::vector<Mark> track;
  float owed = 0; int owedTo = -1;              // what the strike does that waits for somebody thrown ahead, and whose it is, see LastingDef::strike
  float still = 0, stillWide = 0; glm::vec2 stillAt{0};    // seconds left of the bubble, its radius and middle
  // Of whoever has seen somebody with a court: how mad it is, 0..1, and by whom; seconds since it looked there; that the third act is on for it; seconds until a mask can touch it again.
  float madness = 0, unseen = 100, jolted = 0; bool undone = false; int madBy = -1;
  uint8_t cue = 0;                                         // the Slot it may not use, for as long as it has the lasting effect CourtDef::script
  // Of somebody with a court: seconds left of the mask, and out of sight; seconds left to choose what to forbid, and whom.
  float masked = 0, vanished = 0, scripting = 0; int scriptFor = -1;
  // Somebody with a clapper, see BellDef. bob: where its middle is; rope: how much of the chain is paid out; bobTime: seconds since `clapper` changed; caught: seconds that something has been in the way of
  // the chain; rung: until each fighter can be hurt by it again; tolling: seconds left of a Toll; tolls: hits at full speed in it; slung: how fast it swings around what it is moored to, and which way; hook: where it will be stuck.
  Clapper clapper = Clapper::Held; glm::vec2 bob{0}, bobVel{0}; float rope = 0, bobTime = 0, caught = 0; std::vector<float> rung; float tolling = 0; int tolls = 0; float slung = 0; int8_t slungWay = 1; glm::vec2 hook{0};
  float stock[kInputSlots]{};                              // charges, for abilities that have more than one
  float shield = 0, shielded = 0;                          // takes damage first, and seconds it lasts
  bool vivid = false; float turned = 100;                  // its cameras light up what they see; seconds since that was switched on or off
  float hearing = 0, shown = 0;                            // seconds: hears every opponent, is visible to the other side wherever it is
  int material = 0, supply = 0;                            // what the next `supply` buildings are made of, 0 = the usual
  // The deck: every card of it, the pile it is drawn from (the last one is on top), and the hand in the order it was drawn. `bag` counts the hand.
  std::vector<uint8_t> library, pile, hand;
  float draw = 0, draft = 0;                               // seconds until the next card; until the next offer, or while there is one, until it is decided
  uint8_t offer[kOffered]{kNoCard, kNoCard, kNoCard}, marked = 0;
  float growing = 0; int perch = 0, foothold = 0; uint8_t lift = 0;   // seconds until a shot can grow again; the thing it stands on, and the one a jump would lead to (ids, 0 = none); storeys above the ground
  bool offered() const { return offer[0] != kNoCard; }
  bool up() const { return lift > 0; }                     // blows, blasts and traps on the ground don't reach it
  uint8_t items[kItems]{}; float itemWait[kItems]{}, itemFor[kItems]{};    // place in ShopDef::items + 1, 0 = nothing; seconds until its power is ready, and how long that takes in all
  float itemTally[kItems]{}, itemTime[kItems]{}; glm::vec2 itemSpot[kItems]{}; int itemMate[kItems]{};   // for tricks: something counted, seconds left, a place, a fighter + 1
  uint8_t imbued[kItems]{};                                // the Slot of the ability that an item with ItemDef::imbue is bound to, 0 = none
  int8_t called = -1;                                      // creatures: the Slot of the ability that called them
  uint16_t boons[kBoons]{};                                // how much of each of ShopDef::boons it has for good, in quarters
  float quests[kFusions]{}, lunged = 0;                    // how far it is with each quest, see FuseDef::place; seconds left in which a hit counts as an ambush
  uint64_t trod = 0;                                       // for Trick::Walk: whom it has walked through
  bool monster() const { return brain == Brain::Creature && !fly && !twin; }  // called by somebody, or at home here: nobody who plays
  int worth[kItems]{}, gold = 0; bool done = false;        // what each sells for; done: has finished shopping
  uint8_t choices[kChoices]{};                             // in a draft: what there is to choose from in this round, as in `items`
  float ground = 0, power = 0, quick = 0, mud = 0; bool cover = false; };  // from the things it stands on: faster, stronger, quicker cooldowns, slower, out of sight
// How much larger than usual an ability is, and how much farther it reaches.
struct Extent { float size = 1, range = 1; bool usual() const { return size == 1 && range == 1; } };
Effect scaled(Effect e, const Extent& by);       // what comes out of an ability of that extent
struct Projectile { int id = 0, owner = 0, team = 0; glm::vec2 pos{0}, vel{0}; float radius = .2f, travelled = 0; Effect effect;
  uint64_t hitMask = 0; int slot = -1; int side = 0, bounced = 0;
  int shot = 0;                                  // counts for Trick::Streak: the id of the first of those that were fired together. 0 = no longer, or never did
  int16_t def = -1; bool home = false; uint8_t sent = 0;
  bool level = true; float height = 0, climb = 0;   // level: at no height in particular. Otherwise metres above the ground, and how much that changes for each metre on the way, see EyesDef
  int through = 0, last = 0; bool warped = false;           // through: as for a Fighter; last: the thing a shot that nothing stops has just gone through; warped: has been through a portal
  uint8_t bore = 0, caught = 0, met = 0; };                            // 1: will go through a wall, 2: has done so, and nothing stops it any more. caught: hangs in the bubble of this id + 1 as long as it is in there. met: the last one that has stopped it
  // def: the character the effect belongs to, which isn't the owner's once the shot was sent back; home: the thrown weapon on its way back, through walls; sent: times it was sent back
  // hitMask: fighters already hit, one bit per id; side: -1 or 1 for the outer ones of a volley side by side, the way they turn off when they are told to
struct Lob { int id = 0, owner = 0, team = 0, slot = -1; glm::vec2 from{0}, to{0}; float time = 0, flight = 0; Effect effect; int16_t def = -1; uint8_t sent = 0, caught = 0, met = 0;  // def, sent, caught, met: as for a Projectile; goes off at flight + effect.fuse
  bool landed() const { return time >= flight; }
  glm::vec2 pos() const { return landed() || flight <= 0 ? to : from + (to - from) * (time / flight); } };
struct Echo { int id = 0, owner = 0, team = 0, slot = -1; glm::vec2 from{0}, to{0}; float time = 0, duration = .2f, radius = .5f; Effect effect; uint64_t hitMask = 0;  // the shadow of a dash; time < 0 = still to come
  float along() const { return duration <= 0 ? 1.f : glm::clamp(time / duration, 0.f, 1.f); } glm::vec2 pos() const { return from + (to - from) * along(); } };
struct Thing { int id = 0, owner = 0, team = 0, slot = -1; int16_t def = 0, kind = 0;     // kind: index in CharacterDef::things of character `def`
  glm::vec2 pos{0}; float angle = 0, health = 0, age = 0; int uses = 0; float since = 100;     // times it went off, seconds since the last time
  int by = -1; int next = 0, loot = 0; float tick = 0; int from = -1; uint8_t gone = 0; int taker = -1; uint8_t rarity = 0; uint8_t level = 1;
  glm::vec2 goal{0}; float ride = 0, rest = 0; int orders = 0; uint64_t hitMask = 0; float longer = 1; Extent extent{}; };   // gone: 1 its time is over, 2 destroyed, 3 taken by `taker`, 4 it rolls  // goal, ride: where an order takes it and seconds until it is there; rest: until the next one; orders: how many it had  // who set it off, its next effect, loot thrown out so far; from: id of the thing it came out of; rarity: of the weapon that lies there; level: storeys of a card that has grown; longer: factor on its life
// Food for somebody with a long body, see CoilDef. look: any number, for the eye.
struct Orb { glm::vec2 pos{0}; float worth = 1, age = 0; uint8_t look = 0; };
// Squares that open or are open, see EffectKind::Squares. One bit of `cells` for each that is still there: cell n is on line n / kReach, n % kReach + 1 squares out.
struct Board { int id = 0, owner = 0, team = 0, slot = -1; glm::vec2 pos{0}; float age = 0; Effect effect; uint64_t cells = 0, hitMask = 0;
  static constexpr int kReach = 8, kCells = 64;
  bool has(int n) const { return cells >> unsigned(n) & 1; }
  int ring(int n) const { return n % kReach + 1; }
  glm::vec2 cell(int n) const {
    constexpr int kX[8] = {1, 1, -1, -1, 0, 1, 0, -1}, kY[8] = {1, -1, -1, 1, 1, 0, -1, 0};
    return pos + glm::vec2(float(kX[n / kReach]), float(kY[n / kReach])) * (effect.size * float(ring(n)));
  }
  float opens(int n) const { return effect.fuse + effect.step * float(ring(n) - 1); }
  bool open(int n) const { return has(n) && age >= opens(n) - 1e-4f && age < opens(n) + effect.open; }
  float ends() const { return effect.fuse + effect.step * float(effect.reach - 1) + effect.open; } };
// A noise that somebody can hear who is blind or listens: a light in the dark at the place where it was made. Noises that no ear can catch
// aren't kept, so the list is empty in most fights.
struct Noise { int owner = 0; glm::vec2 pos{0}; float loud = 1, age = 0, life = 1; uint64_t ears = 0;   // ears: who hears it, one bit per fighter
  int lit = 0; bool body = true; };                        // stacks of Lit on whoever made it; body: made by the body itself, not by what it threw or built
struct Zone { int id = 0, owner = 0, team = 0, slot = -1; glm::vec2 pos{0}; float radius = 1, age = 0, life = 1, next = 0; Effect effect; };  // burning ground
// Fighter::id is its index in World::fighters(). castTime counts up from the start of the cast; cooldown[] counts down.
// Event fields: `fighter` acts and `other` is acted upon.
//  CastStart   fighter, slot, pos, dir, amount = seconds until the first effect, fx = ability fx (area marker: Fighter::castPoint)
//  EffectFired fighter, slot, pos (cone: caster, projectile: muzzle, burst: centre, lob: hand), dir, amount = cone range or radius. Not sent for dashes
//  Hit         fighter = attacker, other = victim, slot, pos on the victim, dir = push direction, amount = damage, type, pick = 1 for the head
//  WallHit     fighter = owner of a projectile that struck a wall, the border or the ground, pos, dir = travel direction, amount = metres above the ground, 0 = at no height in particular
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
//  Reflected   it sent a shot back, pos, dir = the new direction. other = -1: a fighter did it with the weapon, or with a ward around them
//  Charged     fighter, slot: a charge is full
//  Rays        fighter = owner, slot, pos, dir, amount = how far this one goes, fx
//  Returned    fighter: the thrown weapon is back in hand
//  Swallowed   fighter = owner of the thing that did it, pos: a shot is gone
//  Summoned    fighter = the creature, other = owner, pos, dir. Expired: its time is over (without a Death)
//              A wild creature has no owner: other = -1
//  Tribute     fighter = the creature that is given up, amount = its character. The new one follows with Summoned under the same id
//  Became      fighter, amount = the character it is from now on
//  Aided       fighter, amount = health or shield given, fx = "heal", "shield", "boost", "supply", "haste", "hear", "loaded" or "bore".
//              fx = "found": slot and pick tell what it was, amount = its rarity (attack) or how many there are now
//  ShieldBroke fighter
//  Hunger      pick = 0 the safe area begins to shrink, 1 nothing is left of it; pos = its middle
//  Drew        fighter, slot, pick: the card, amount = cards in the hand now. Discarded: the same for one that was given up
//  Offered     fighter: new cards to choose from. Drafted: slot, pick = the one that was taken
//  Grown       fighter, other = the thing that hangs there now, pos, amount = its storeys
//  Perched     fighter, other = the thing it landed on, amount = storeys
//  Ordered     fighter = owner, other = the thing that sets out, pos, dir, amount = seconds until it is there
//  Squares     fighter = owner, slot, pos = the middle: the first ones open, amount = how far they reach, fx
//  Stepped     fighter = owner, other = who stepped on a square that goes out, pos = its middle, fx
//  Bounced     fighter = owner of a shot that came back off a wall, pos, dir = the new direction, fx
//  Answered    fighter, slot, other = whose blow came to nothing and is answered now, fx of that blow
//  Reaped      fighter, slot, other = whose stacks were taken, pos, amount = how many, fx
//  Rolled      fighter, slot, other = the thing that begins to roll, pos, dir, fx = its id
//  Slammed     fighter, slot, other = who was run into a wall, pos, dir, fx
//  Knell       the bell of a large arena shows everybody where the others are, see World::kKnell
//  Rifted      fighter, pos: gone into the rift, or out of it above if amount > 0, which is how high. Alighted: back on the ground
//  Ate         fighter, pos = where the orb was, amount = its worth
//  Sprinted    fighter, pos, dir, amount = 1 it begins, 0 it is over
//  Turned      fighter = owner of a shot that a long body stopped, other = whose body, pos, dir = away from the body, fx
//  Dragged     fighter, slot, pos, amount = how far it reaches, fx. An EffectFired as well
//  Broken      fighter, slot, def, pick: its cast ended before anything came of it, so what it cost is given back
//  Moved       fighter, slot, other = who did it, pos = where it was, dir, amount = how far it went at once, fx: of the shot, or the id of the portal
//  Passed      fighter = owner of a shot that went into a portal, slot, other = the portal, pos, dir, amount = id of the shot, fx
//  Refitting   fighter, pos: gone into the hangar. Fitted: slot, pick = the place in HangarDef::refits, amount = how many times it is built in now, fx = its id
//  Inbound     fighter, pos = where it will be, amount = seconds until then; don't interpolate. Arrived: it is there
//  Flown       fighter has changed places with other, another body of its swarm; pos = where fighter was until then, amount = 1 if that body is dead
//  Startled    fighter = whose swarm it is, other = who didn't see it coming, slot, pos = of the victim, dir, amount = stacks of dread it has now
//  Fallen      fighter, pos: its last body is gone, amount = 1 if that was its own blast. Emerged: a new one hatches at pos, amount = seconds until it can act
//  Slipped     fighter, slot, pos, amount = seconds until SlipOver, when everybody can see again where it is
//  Posted      fighter, other = the body that was sent, pos = where to, pick = the how many-th. Unrolled: the places are chosen on the whole map from now on.
//              Recalled: all that had no new place yet are on their way to where fighter is
//  Gathered    fighter, slot, pos, dir, amount = radius, fx: everybody around it is there now. A Moved for each of them follows
//  Battered    fighter = who did it, slot, other = the piece of the arena that was hit, pos, dir = the way of the blow, amount = the share of its health it lost, fx = what it is made of,
//              pick = the Force. Crumbled: the same when nothing is left of it
//  Dented      the same for a crate: other = its id. Smashed: it is gone, pos = where it stood
//  Skipped     fighter = who is gone until then, other = who did it, pos, amount = seconds. Rejoined: is back
//  Opened      fighter, slot, pos, dir: a window into the past, amount = seconds it stays. Shut: it is gone
//  Crossed     fighter has gone through it, pos, dir, amount = 1 into the past, 0 back. other: the id of a shot instead of the fighter, or -1
//  Rewritten   something else has happened to `fighter`: other = whose doing it is, pos = where it was until now, dir = the way from there, amount = how much more health
//              it has than before. pick: 1 = it is alive after all. A Death follows for whoever has been dead for a while now
//  Parted      fighter, other = the second self, amount = seconds. Chosen: other = the one that never was, pos = where that was, pick = 1 if the fighter changed places with it
//  Lent        fighter, other = the self from the future, pos = its door, amount = seconds. Left: it is gone, pos, pick = 1 if it fell or had only been planned: there is no debt then
//  Retracing   fighter, pos: has gone in and repeats it now. Lapsed: not well enough, amount = the health it costs; pick = 1: never went in. Repaid: it is over, amount = the share that went well
//  Rehearsing  fighter, pos: out of the world to plan, amount = seconds. Enacted: back, and other = the self that does it now
//  Stilled     fighter, slot, pos = the middle of its bubble, amount = seconds. Stirred: time goes on there, amount = shots that hung in it
//  Caught      fighter = whose shot was stopped in a bubble, other = whose bubble, pos, dir = where it will fly on to, slot
//  ShopOpened, ShopClosed. Bought, Sold: fighter, item, fx = its id, amount = gold. Fused: fighter, item, fx. Quested: the same, its quest is done
//  Earned      fighter, pos = where it came from, amount = gold
//  Hatched     fighter, item, pick = the place in ShopDef::boons of what it got, amount = how much of it, other = how many came before it. One for each
//  ItemUsed    fighter, item, pos, dir, fx = its id, amount = seconds until it is ready again. ItemSprung: the same for one that went off by itself, other = who was struck
//  Maddened    fighter = who has seen too much, other = whom, pos, pick = the act that begins, 1 or 2. Entranced: the third one. Woken: that is over
//  Scripting   fighter, slot, other = whom it writes for, amount = seconds left to choose. Shelved: nothing was chosen
//  Scripted    fighter, slot, other = who may not do it, pick = the Slot, amount = seconds. OffScript: other has done it anyway, pos, dir
//  Beheld      fighter wears a mask, other has struck it, pos, amount = the madness that brought
//  Clanged     fighter = whose clapper has hit a wall, pos, dir = the way it was going, amount = its speed, fx = "stone" and so on. WallHit isn't sent for it
//  Moored      fighter, slot, pos: it is stuck there now. Launched: the fighter lets go of it, pos, dir, amount = speed
//  Tolled      fighter, other = who was hit at full speed during a Toll, pos, amount = how many that makes. TollOver: fighter, amount = how many there were, pick = 1 if something ended it early
// item: also with whatever an item's effects cause at once.
// def and pick belong to CastStart, EffectFired and Reload: the character and the choice at that moment.
enum class EventKind : uint8_t { CastStart, EffectFired, Hit, WallHit, DashStart, DashEnd, Death, Respawn, RoundWon, RoundStart,
  HopMissed, Landed, Detonated, Blinded, WeaponSwap, RageFull, RageOver, Reload, EchoStart, Purged, Executed,
  Picked, Placed, Sprung, Struck, Gone, Reflected, Summoned, Expired, Tribute, Became, Aided, ShieldBroke, Hunger, Afflicted,
  Drew, Discarded, Offered, Drafted, Grown, Perched, ShopOpened, ShopClosed, Bought, Sold, ItemUsed, ItemSprung, Ordered, Squares, Stepped, Bounced, Charged, Rays, Returned, Swallowed, Broken, Answered, Reaped, Rolled, Slammed, Rifted, Alighted, Earned, Hatched, Knell, Ate, Sprinted, Turned, Dragged, Moved, Passed, Gathered,
  Noted, Missed, Sung, Refitting, Fitted, Inbound, Arrived, Promised, Prized, Claimed, Pinged, Seized, Cooled, Flown, Fallen, Emerged, Slipped, SlipOver, Posted, Unrolled, Recalled, Startled, Battered, Crumbled,
  Skipped, Rejoined, Opened, Shut, Crossed, Rewritten, Parted, Chosen, Lent, Left, Retracing, Lapsed, Repaid, Rehearsing, Enacted, Stilled, Stirred, Caught,
  Maddened, Entranced, Woken, Scripting, Shelved, Scripted, OffScript, Beheld, Dented, Smashed, Clanged, Moored, Launched, Tolled, TollOver, Fused, Quested };   // Noted: a press in or out of time, `amount` is the Verdict; `note` is which one of the song or -1, `pick` its key. Missed: a note went by. Sung: a song is over, `amount` is how well it went, 0..1 and more with encores, `note` its mistakes, -1 = it was ended early, -2 = the wind ran out, -3 = hardly a note was hit and it fell apart. Both and Noted: `item` is the pitch of the note
  // Promised: a prize comes in World::kPrizeWarning seconds. Prized: it is there, `pick` is its Prize::Kind. Claimed: `fighter` has it. Pinged: `fighter` calls its team to `pos`, `pick` 1 = for help.
struct Event { EventKind kind{}; int fighter = -1, other = -1, slot = -1; glm::vec2 pos{0}, dir{0,1}; float amount = 0; std::string fx; int def = -1, pick = 0; DamageType type = DamageType::Magical; int item = -1; int note = -1; bool then = false; };      // then: in the past behind a window, where only whoever has gone through it sees it
// What lies in the middle just now, if anything. Whoever stands in its circle for kHold seconds without an opponent there takes it for the team.
struct Prize { enum Kind : uint8_t { None, Hoard, Shrine }; uint8_t kind = None; int8_t team = -1; float held = 0; bool due = false; static constexpr float kHold = 3; };
enum class Phase : uint8_t { Countdown, Fighting, RoundOver, Shop };   // Shop comes before the countdown, if it is open at all
enum class Market : uint8_t { Closed, Rounds, Open, Draft };        // Rounds: between the rounds, for gold. Open: at any time and for nothing. Draft: between the rounds one out of a few, see ShopDef::draftTiers
// One of the things in the arena that can be broken: a part of a wall, or a prop that is in nobody's way. shape: where it stands.
struct Piece { int wall = -1, part = 0, prop = -1; Wall shape{}; };
struct Damage { uint16_t piece = 0; float left = 0; };             // a piece that isn't whole any more; left 0 = it is gone
// One with a little gold in it. look: any number, for the eye.
struct Crate { int id = 0; glm::vec2 pos{0}; float angle = 0, health = 0; uint8_t gold = 0, look = 0; bool gone = false;
  static constexpr float kHealth = 9, kRadius = .46f, kHeight = .8f; };
struct Again { int owner = 0, item = 0; float left = 0; glm::vec2 pos{0}, aim{0}; Effect effect;    // an attack that will happen once more, from where it was made
  int slot = -1; uint8_t pick = 0; bool here = false, first = false; };   // here: an ability instead, see ItemDef::twice, from where its owner is by then; pos.x is how far it goes, aim the way of a dash. first: of its effects
constexpr int kWild = 8;                                           // the team of all wild creatures
constexpr int kTeams = 8;                                          // so many can keep a score; Fighter::team below that
class World {
public:
  static constexpr float kStep = 1.f / 60.f;
  static constexpr float kLastingTick = .5f;             // seconds between two bites of a lasting effect that hurts
  static constexpr float kPullOut = .35f;                // seconds until a weapon just turned to can fire
  static constexpr float kCountdown = 1.5f, kRoundOver = 3.f, kBetween = 1.4f, kDummyRespawn = 2.f;
  static constexpr float kBuffer = .25f, kPatience = .7f;   // seconds a press is remembered: while its ability cools down, and in all while another move or a stun is in the way
  static constexpr float kAfterBreak = .35f;             // seconds until a cast that was broken off can be tried again
  static constexpr float kAgainAnew = 1.5f;              // and to press the second part of an ability anew, if that was broken off
  static constexpr float kOpening = 5.f;   // of a real match, see opening()
  static constexpr float kNearly = .6f;                  // of a note that was only close to the beat
  static constexpr float kKnell = 3;                     // seconds for which everybody is shown after a stroke of the bell, see ArenaDef::knell
  World(ArenaDef arena, std::vector<CharacterDef> defs, uint32_t seed = 1, ShopDef shop = {});
  int addFighter(int def, int team, Brain, glm::vec2 pos);
  std::vector<glm::vec2> places(const std::vector<int>& teams) const;   // a good place to start for a fighter of each of these teams: two teams face each other, more stand in a circle
  void leaveTo(int fighter, BotLevel);                   // its player has gone, a bot plays on. Online at the same step for everybody
  void setLevel(int fighter, BotLevel level) { if (fighter >= 0 && size_t(fighter) < memory_.size()) memory_[size_t(fighter)].level = level; }   // of a bot, Normal unless told
  void seat();                                           // makes room for the creatures of the fighters; to be called after the last addFighter, or the first step does it
  void step(const Input& human);                         // advance exactly kStep; clears and refills events
  void step(const Input* byFighter, size_t count);       // the same with an input for each fighter; only Brain::Human ones are used
  // Whoever wins this many rounds wins the match, 0 = it never ends. The safe area of a round closes until nothing is left of it after `limit` seconds,
  // 0 = it never does.
  void hasten(int fighter) { for (int s = 0; s < SlotCount; ++s) if (s != Attack && s != AltAttack) fighters_[size_t(fighter)].cooldown[s] = std::min(fighters_[size_t(fighter)].cooldown[s], 1.f); }      // for practice: nobody waits long for anything
  float pause() const { return rest_; }                  // how long that is
  void rest(float seconds) { rest_ = seconds; }          // between a round and the next one
  void playTo(int rounds, float limit = 0) { toWin_ = rounds, limit_ = limit; }
  void opening(float seconds) { phaseTime_ = -seconds; } // before the first countdown everybody stands still for that long
  void skipOpening() { if (phase_ == Phase::Countdown) phaseTime_ = std::max(phaseTime_, 0.f); }
  void market(Market m) { market_ = fixed_->shop.items.empty() ? Market::Closed : m; }
  // Groups of wild creatures in the camps of the arena. To be called before seat(). Whoever kills one gets its gold, or some health if there is no shop.
  void camps(bool on) { wild_ = on && !arena().camps.empty(); }
  bool camps() const { return wild_; }
  void prizes(bool on) { prizes_ = on; }                  // something lies in the middle at times, see PrizeDef
  bool prizes() const { return prizes_ && arena().prize.exists(); }
  const Prize& prize() const { return prize_; }
  void crates(bool on) { crated_ = on; }                  // with gold in them, at random places. See CratesDef
  bool crates() const { return crated_ && arena().crates.exists(); }
  const std::vector<Crate>& boxes() const { return crates_; }
  const Crate* crateAt(int built) const;                 // the one that a wall in built() belongs to, or null
  bool prizeIn(float seconds) const;                     // one comes in the step that is so far away
  static constexpr float kPrizeWarning = 8;              // seconds everybody knows about it before
  static constexpr float kCampReturn = 60;               // seconds from the death of the last one of a group until all of them are back
  static constexpr float kBalm = .1f;                    // health for every piece of gold that is of no use
  void restart();                                        // new round, keeps the score
  Input botInput(const Fighter&);                        // works for any brain, so a human seat can be put on autopilot
  const std::vector<Fighter>& fighters() const { return fighters_; }
  const std::vector<Projectile>& projectiles() const { return projectiles_; }
  const std::vector<Lob>& lobs() const { return lobs_; }
  const std::vector<Zone>& zones() const { return zones_; }
  const std::vector<Echo>& echoes() const { return echoes_; }
  const std::vector<Thing>& things() const { return things_; }
  const std::vector<Noise>& noises() const { return noises_; }
  const std::vector<Board>& boards() const { return boards_; }
  // Long bodies, see CoilDef
  const std::vector<Orb>& orbs() const { return orbs_; }     // only for those who eat them: nobody else may be shown any
  bool coils(const Fighter& f) const { return def(f.def).coil.exists() && !f.trail.empty(); }
  float length(const Fighter& f) const;                      // metres, of as much of it as there is
  float thickness(const Fighter& f) const { const CoilDef& c = def(f.def).coil; return c.at(c.thick, f.bulk); }
  float thickness(const Fighter& f, float far) const;        // so many metres behind where it stands, see coilShape()
  float touch(const Fighter& f) const { const CoilDef& c = def(f.def).coil; return 1 + c.stronger * std::clamp(f.bulk / std::max(1.f, c.most), 0.f, 1.f); }     // factor on what its body does
  struct Skull { glm::vec2 back{0}, front{0}; };
  Skull skull(const Fighter& f) const;                       // the middle line of a long head, as far as no wall is in its way
  glm::vec2 flesh(const Fighter& f, glm::vec2 p) const;      // where it can be hurt closest to p, less its radius: where it stands, or a point of its skull
  float cheek(const Fighter& f, glm::vec2 at) const;         // from a point of that line to the side of the head
  bool brushes(glm::vec2 a, glm::vec2 b, float radius, const Fighter& f, float& t, float share = 1) const;    // sweepHits() against that; share: of its radius
  static glm::vec2 along(const Fighter& f, float far);       // the point of the body that is so many metres behind the head
  // The first body of another team in the way of something `radius` wide, or null. at: which part of the way it gets; normal: away from that body
  static constexpr float kScour = .4f;
  float stormReach(const Fighter& f) const;                  // metres around it
  const Effect* storm(const Fighter& f, int* slot = nullptr) const;     // that it can call up, or null; slot: of that ability
  const Fighter* stormOver(const Fighter& f) const;          // whose storm carries it along, or null
  const Fighter* scales(int team, glm::vec2 from, glm::vec2 to, float radius, float& at, glm::vec2& normal) const;
  // Time, see ClockDef and clock.cpp
  struct Window { bool open = false; int owner = -1; glm::vec2 pos{0}; float angle = 0, half = 1.3f; int since = 0, until = 0; bool inside = false, touched = false, ready = true, held = true; };   // since, until: steps; inside: its owner is in the past; touched: something has gone in, so the present has to be worked out anew; ready: its owner has been away from it since going through; held: the key of the ultimate was down
  const Window& window() const { return window_; }
  float windowLeft() const { return window_.open ? float(window_.until - tick_) * kStep : 0.f; }
  const World* then() const { return window_.open ? then_.get() : nullptr; }    // the world behind the window, as it was so many seconds ago
  bool inside(const Fighter& f) const { return window_.open && window_.inside && window_.owner == f.id; }
  World thenFor(int fighter) const;                          // the same for the eyes of whoever has gone in: there they have their own seat, and who they were then has the spare one
  int stranger(int fighter) const;                           // the seat of the self that went through the window
  const Fighter* other(const Fighter& f) const;              // its second self, or the one from the future; null if there is none
  float hurry(const Fighter& f) const;                       // a fraction that the counters on its opponents make it faster
  float worn(const Fighter& f) const;                        // the share of any damage that gets through to it, see ClockDef::worn
  bool piles(const Fighter& f) const;                       // a card can grow already, but only onto one that hangs
  float untold(const Fighter& f) const;                      // seconds until enough of the past is known for a window, 0 = there is
  bool timely(const Fighter& f, int slot, int pick) const;    // nothing about time is in the way of this ability just now
  int halted(glm::vec2 p, int team) const;                   // for what this team has sent there no time passes, see EffectKind::Still: the id of whoever made the bubble + 1, 0 = it does
  float drag(const Fighter& f) const;                        // share of its running speed that such a bubble leaves this one: all of it to whoever made it and to its selves
  bool rewriting() const { return again_ != nullptr; }       // the present is being worked out anew
  const Input* pressed(int fighter) const;                   // in the last step, or null
  int tick() const { return tick_; }
  const Thing* piece(const Fighter&, glm::vec2 aim) const;   // the one that would take an order now, or null
  glm::vec2 bound(const Thing&, glm::vec2 aim) const;        // where that order would take it
  bool commands(int def) const;                              // whether this character has any
  bool hears(const Fighter& f, const Noise& n) const { return n.ears >> unsigned(f.id) & 1; }
  bool byEar(const Fighter& f) const { return f.act != Act::Dead && (f.hearing > 0 || def(f.def).blind); }   // sees noises as lights
  const LastingDef& lasting(int kind) const { return fixed_->lasting[size_t(kind)]; }
  // Swarms, see SwarmDef
  int dread(const Fighter& f) const { int most = 0; for (const Status& s : f.lasting) if (s.by >= 0 && def(fighters_[size_t(s.by)].self).swarm.dreadIndex == s.kind) most = std::max(most, s.stacks); return most; }   // how much a swarm frightens it
  bool startles(const Fighter& body, const Fighter& victim) const;       // a blow of this body of a swarm would come as a surprise now
  bool loadsByHand(const Fighter& f) const { const CharacterDef& d = def(f.def); return ability(f, Slot::Attack).shells > 0 && !d.grow.exists() && !d.swarm.exists() && !commands(f.def); }      // Input::grow loads the weapon, unless it has another meaning
  bool swarms(const Fighter& f) const { return !f.fly && def(f.self).swarm.exists(); }
  float bodyOf(const Fighter& f) const { return std::max(1.f, most(f) * def(f.self).swarm.body); }       // the full health of each body of this swarm
  int bodies(const Fighter& f) const;                        // how many there are, with the one that is flown
  float bodyLeft(const Fighter& f) const { return std::min(f.fly ? f.health : f.body, (f.fly ? fighters_[size_t(f.owner)] : f).health); }      // what it takes to kill this body: no more than its owner has left
  float slipTime(const Fighter& f) const { const SwarmDef& s = def(f.self).swarm; return s.slow * (1 + 1 / s.slows); }
  float hatchesIn(const Fighter& f) const;                   // seconds until a swarm without any body has one again
  float slipReach(const Fighter& f) const;                   // how far it can be by now from where its slip began
  bool raving(const Fighter& f) const { return (f.fly ? fighters_[size_t(f.owner)] : f).frenzy > 0; }
  const Fighter* nextBody(const Fighter& f, glm::vec2 aim, uint64_t but = 0) const;    // the one it would fly next: close to the opponent who is closest just now, or else to the aim. but: not those, a bit for each. Null if there is none
  const Fighter* toPost(const Fighter& f, glm::vec2 aim) const;      // whose place comes next while it sends the others out: the closest to it. Null = all of them have one
  bool swarmSees(const Fighter& f, glm::vec2 p, float radius = 0) const;       // one of the bodies it doesn't fly has this in view
  // Madness, see CourtDef and court.cpp
  static constexpr float kVanished = .15f, kShelved = 1.5f;     // kShelved: seconds until a list that was closed can be opened again
  const CourtDef* court(const Fighter& f) const { return f.madBy >= 0 ? &def(fighters_[size_t(f.madBy)].self).court : nullptr; }        // whose doing the madness of this one is, or null
  int act(const Fighter& f) const { const CourtDef* c = court(f); return !c ? 0 : f.undone ? 3 : f.madness >= c->acts[1] ? 2 : f.madness >= c->acts[0] ? 1 : 0; }
  float beholds(const Fighter& viewer, const Fighter& king) const;     // whether it looks at that one now, 0 or 1. In between for somebody who only hears it
  const Fighter* regentFor(const Fighter& f) const;      // the nearest enemy it would go mad over
  bool unmasked(const Fighter& f) const { return f.act != Act::Dead && std::any_of(fighters_.begin(), fighters_.end(), [&](const Fighter& o) { return o.undone && o.madBy == f.id; }); }
  int figments(const Fighter& viewer, const Fighter& king) const;      // how many copies of it this one sees
  glm::vec2 figment(const Fighter& viewer, const Fighter& king, int n) const;    // where the n-th one stands, counted from 0
  const Fighter* audience(const Fighter& f) const;                     // the opponent whom it would write a script for now, or null
  bool scriptable(const Fighter& f, int slot) const { return slot > Slot::Attack && slot < kInputSlots && f.act != Act::Dead && def(f.def).abilities[slot].exists(); }
  int scripted(const Fighter& f) const;                                // the Slot it may not use, 0 = none
  float scriptLeft(const Fighter& f) const;
  const Thing* robes(const Fighter& f) const;                          // the youngest that it has left behind, or null
  bool staged(const Fighter& f) const;                                 // is on a stage of whoever drives it mad
  bool cues(const Fighter& f, int slot, int pick) const;               // nothing about scripts is in the way of this ability just now
  // A clapper, see BellDef and bell.cpp
  bool heaves(const Fighter& f) const { return def(f.def).bell.exists(); }
  const Effect* clapper(const Fighter& f) const { return heaves(f) ? &def(f.def).abilities[Slot::Attack].effects.front() : nullptr; }      // what it does at full speed
  float momentum(const Fighter& f) const { return std::clamp(glm::length(f.bobVel) / std::max(.1f, def(f.def).bell.full), 0.f, 1.5f); }      // 1 = full speed
  float louder(const Fighter& f) const { return f.tolling > 0 ? 1 + def(f.def).bell.louder * float(f.tolls) : 1.f; }
  // Items
  const ShopDef& shop() const { return fixed_->shop; }
  Market market() const { return market_; }
  float shopTime() const;                                    // how long it stays open, 0 = until everybody is done
  bool trading() const { return market_ == Market::Open || phase_ == Phase::Shop; }
  const ItemDef* item(const Fighter& f, int place) const { return place >= 0 && place < kItems && f.items[place] ? &shop().items[size_t(f.items[place] - 1)] : nullptr; }
  int placeOf(const Fighter& f, int item) const { for (int i = 0; i < kItems; ++i) if (int(f.items[i]) == item + 1) return i; return -1; }
  int keyed(const Fighter& f, int key) const { for (int i = 0; i < kItems; ++i) if (const ItemDef* d = item(f, i); d && d->power.when == When::Key && key-- == 0) return i; return -1; }   // the place that this key uses, or -1
  // A match that goes on where others ended: so many rounds of a draft are over already, `fighter` carries what it had, and each bot what it would have
  // drafted until then. After market() and seat(), before the first step.
  void resume(int rounds, int fighter, const uint8_t (&items)[kItems], const uint8_t (&imbued)[kItems], const float* quests = nullptr);     // quests: kFusions of them
  bool betweenRounds() const { return market_ == Market::Rounds || market_ == Market::Draft; }
  int draftTier() const { const std::vector<int>& t = shop().draftTiers; return t.empty() ? 1 : t[std::min(size_t(round_ - 1 + ahead_), t.size() - 1)]; }   // of what is offered before this round
  int placeFor(const Fighter& f, int item) const;            // where it would go, or -1 if there is no room. In a draft the weakest one makes room
  Deal takes(const Fighter& f, int item) const;              // whether it could carry it, whatever it costs
  int price(const Fighter& f, int item) const;               // less what its part is worth, if that is there
  Deal deal(const Fighter& f, int item) const;
  const Thing* relic(const Fighter& f, int place) const;          // what this item has put into the world, if it is still there
  bool lasts(const Fighter& f, Trick kind) const;                 // whether an item with this trick is at work just now
  bool walks(const Fighter& f) const { return lasts(f, Trick::Walk); }
  bool ghostly(const Fighter& f) const { return lasts(f, Trick::Ghost); }
  bool fuses(int item) const { return market_ != Market::Open && shop().items[size_t(item)].fuse.exists(); }     // is made out of others. In training it can simply be taken
  bool parts(const Fighter& f, int item) const;              // has everything that this one is fused from
  float quest(const Fighter& f, int item) const;             // how much of its quest is done, up to FuseDef::amount
  int meant(const Fighter& f, int item) const;               // the one that it could fuse this one into, because it has everything for it, or -1
  bool suits(const Fighter& f, int item) const;              // whether it is of any use to it: more ammo is nothing for a sword
  bool imbues(const Fighter& f, int item, int slot) const;   // whether this item can be bound to the ability in this slot
  int bestFor(const Fighter& f, int item) const;             // the Slot that a bot would choose, and that it is bound to until the player has chosen. 0 = none
  bool prey(const Fighter& f) const;                         // whether there are monsters it could hunt
  int laid(const Fighter& f, int place) const;               // what the egg in this place is worth now
  int brood(const Fighter& f, int place) const;              // and how many boons are in it
  bool drafted(const Fighter& f) const;                      // has taken one of its choices
  Extent extent(const Fighter& f, int slot) const;           // of this ability, with its items. Whatever reads a range or a radius out of an ability has to ask for it
  int twice(const Fighter& f, int slot) const;               // the place of an item that repeats this ability, or -1
  Stats gift(const Fighter& f, int slot) const;              // of all items that are bound to this ability
  Effect refitted(const Fighter& f, int slot, Effect e) const;          // with what was built in
  bool rebuilt(const Fighter& f, int slot) const;            // whether that makes a difference to the shots of this ability
  int burden(const Fighter& f) const;                        // stacks of harmful effects that come in stacks
  Stats stats(const Fighter& f) const;                       // of all items together. Creatures get the damage, resistance and effect durations of their owner's
  float most(const Fighter& f) const { return f.owner < 0 || f.twin ? whole(f, stats(f)) : f.fly ? bodyOf(fighters_[size_t(f.owner)]) : std::max(1.f, def(f.def).health); }   // full health
  float whole(const Fighter& f, const Stats& s) const { return std::max(1.f, (def(f.def).health + s.health) * (1 + s.vigor)); }
  float cooldown(const Fighter& f, int slot, int pick) const; // of an ability, with its items
  float rest(const Fighter& f, int slot, int pick) const;    // the same for a choice with a clock of its own
  int ammo(const Fighter& f, int pick) const;                // the max ammo of one of its weapons, with its items. 0 = needs none
  float reloadTime(const Fighter& f, int pick) const;
  int charges(const Fighter& f, int slot) const;             // how many of that ability can be saved up
  float pace(const Fighter& f, int slot) const { return (slot == Attack || slot == AltAttack ? 1 + stats(f).rate : 1.f) * (1 + hurry(f)); }    // of the clock of a cast
  // A fraction more damage of this type dealt, and less taken: the character file, items and lasting effects.
  float bonus(const Fighter& f, DamageType type) const { return def(f.def).bonus[size_t(type)] + stats(f).damage[size_t(type)]; }
  float anchored(const Fighter& f) const { float left = 0; for (const Status& s : f.lasting) if (lasting(s.kind).anchor) left = std::max(left, s.left); return left; }   // for so long nothing it uses can move it
  bool moves(int def, int slot, int pick) const;             // a dash, a leap, a flight, a sprint, or a shot that changes places
  bool barred(const Fighter& f, int slot, int pick) const { return anchored(f) > 0 && moves(f.def, slot, pick); }
  bool stuck(const Fighter& f, int place) const;             // the same for the key of an item
  float resist(const Fighter& f, DamageType type) const {
    const Stats mine = stats(f);
    float all = std::min(mine.bound[size_t(type)], def(f.def).resist[size_t(type)] + mine.resist[size_t(type)]);
    if (raving(f)) all = 1 - (1 - all) * (1 - def((f.fly ? fighters_[size_t(f.owner)] : f).self).swarm.hard);
    for (const Status& s : f.lasting) all -= lasting(s.kind).weak[size_t(type)] * s.power * float(s.stacks);
    if (type == DamageType::Magical && f.madness > 0) all -= court(f)->weak * f.madness;
    return all;
  }
  float due(const Fighter& f, const Fighter& by) const;      // the damage that `by` could call in from this one with the first Reap that is no ultimate
  int stacks(const Fighter& f, int kind) const { for (const Status& s : f.lasting) if (s.kind == kind) return s.stacks; return 0; }
  const ThingDef& kind(const Thing& t) const { return def(t.def).things[size_t(t.kind)]; }
  // Music
  const SongDef& song(const Fighter& f) const { return def(f.def).ability(f.songSlot, f.songPick).song; }                     // the one being played
  const SongDef::Piece& piece(const Fighter& f) const { return song(f).pieces[f.songPiece]; }
  const SongDef::Sheet& sheet(const Fighter& f) const { return def(f.def).music.sheet(piece(f), f.songPart, f.touch, f.songBeat); }    // the part of it that is on
  // Beats until the music swells, 0 while it does, and -1 if it never will as things are. A blow that comes a little early belongs to the beat it was meant for.
  float untilSwell(const Fighter&) const;
  bool swells(const Fighter& f) const { return untilSwell(f) == 0; }
  bool again(const Fighter& f) const { return f.playing() && size_t(f.songPart) >= piece(f).parts.size(); }     // an encore
  int beat(const Fighter& f) const { const MusicDef& m = def(f.def).music; return f.beat > 0 ? f.beat : m.speeds[f.speed].beats[f.level]; }
  const MusicDef::Hand& hand(const Fighter& f) const { return def(f.def).music.hands[f.touch]; }
  int toBeat(const Fighter& f) const;                        // steps to the closest beat, below zero if it is over
  Verdict judged(const Fighter& f, int off) const;           // a press that many steps before its moment
  float melody(const Fighter& f) const;                      // how well this part went so far, 0..1
  static constexpr int kOvation = 4;                         // beats of rest before an encore
  bool applauded(const Fighter& f) const;                    // the song is at its end, and went so well up to now that it will go on
  float earned(const Fighter& f) const;                      // what the last chord would be worth now, 0..1: how much of the song was played, and how well. Encores add to it
  float played(const Fighter& f) const;                      // how far the song is, 0..1
  float flair(const Fighter& f) const;                       // how much stronger the choice, the level and the run make everything
  const AbilityDef& casting(const Fighter& f) const { return def(f.def).ability(f.castSlot, f.castPick); }   // the cast in progress
  const std::vector<Effect>& castEffects(const Fighter& f) const { return casting(f).list(f.castRaged, f.castLast, f.charged >= 1, f.castBeat); }
  const Thing* atHand(const Fighter& f, int kind) const;     // the closest of its own things of this kind within kAtHand, or null
  int choice(const Fighter& f, int slot) const;              // what pressing the key would do now, for ability()
  const AbilityDef& ability(const Fighter& f, int slot) const { return def(f.def).ability(slot, choice(f, slot)); }
  bool owns(const Fighter& f, int slot, int pick) const;     // false for what has yet to be found
  bool owns(const Fighter& f, int slot) const { return owns(f, slot, choice(f, slot)); }
  float strength(const Fighter& f, int slot, int pick) const; // factor on the damage: how rare the weapon is
  bool opens(const Fighter& f, const Thing& t) const;        // a chest that is still closed, and this fighter can open it
  float wait(const Fighter& f, int slot) const { return wait(f, slot, choice(f, slot)); }   // seconds until it can be used again
  float wait(const Fighter& f, int slot, int pick) const;
  float missed(const Fighter& f, int slot, int pick) const { return slot == Attack && pick < kCarried && def(f.def).ability(slot, pick).missed > 0 ? f.rack[slot][pick] : 0.f; }   // the part of that which is left after a blow that met nothing
  int chosen(int def, int slot) const { int n = 0; for (int i = 0; i < this->def(def).choices(slot); ++i) n += this->def(def).ability(slot, i).chosen(); return n; }   // how many the player turns through
  bool away(const Fighter& f) const;                         // the weapon is thrown
  float ray(glm::vec2 from, glm::vec2 dir, float range, float radius, int team, int* struck = nullptr) const;   // how far a beam gets; struck: the opponent it stops at, or -1
  std::optional<Effect> beam(const Fighter& f) const;                // the one that is on right now, or null
  bool queued(const Fighter& f, int slot) const;             // it was pressed during something else and follows as soon as it can
  const Fighter* creature(int owner, bool boss) const;       // the one in the world that has the least time left, or null
  int creatures(int owner, bool boss) const;
  struct Price { std::vector<int> creatures, things; std::vector<uint8_t> cards; };   // ids of what would be given up
  bool pays(const Fighter& f, const std::vector<int>& needed, int keep = kNoCard, Price* what = nullptr) const;   // whether everything is there; keep: the card that is played
  static bool bursts(const Fighter& f, const Projectile& p) { return p.owner == f.id && p.effect.splash > 0 && !p.home; }     // whether a Detonate of this fighter sets it off
  bool affords(const Fighter& f, int slot, int pick) const;  // everything it needs is there
  bool sooner(const Fighter& f, int slot) const;             // it would have to wait, but what it asks for instead is there
  bool ready(const Fighter& f, int slot) const { return owns(f, slot) && affords(f, slot, choice(f, slot)) && (wait(f, slot) <= 0 || sooner(f, slot)) && timely(f, slot, choice(f, slot)) && cues(f, slot, choice(f, slot)) && !(ability(f, slot).wields && away(f)) && !barred(f, slot, choice(f, slot)); }
  bool fits(const Fighter& f, int code) const;               // may be added to the deck
  struct Spot { glm::vec2 pos{0}; float angle = 0; int def = -1, kind = -1; Extent extent{}; };
  bool spot(const Fighter& f, int slot, glm::vec2 aim, Spot& out) const;   // where the thing of this ability would go
  void spot(const Fighter& f, const Effect& placing, glm::vec2 aim, Spot& out) const;
  const std::vector<Event>& events() const { return events_; }
  int defCount() const { return int(fixed_->defs.size()); }
  const CharacterDef& def(int i) const { return fixed_->defs[size_t(i)]; }
  const ArenaDef& arena() const { return fixed_->arena; }
  Phase phase() const { return phase_; } float phaseTime() const { return phaseTime_; }  // seconds since the phase began; below zero while the countdown still waits
  int score(int team) const { return team >= 0 && team < kTeams ? score_[team] : 0; }     // rounds won
  int bestOf(int but) const { int best = 0; for (int t = 0; t < kTeams; ++t) if (t != but) best = std::max(best, score_[t]); return best; }     // the highest score of all other teams
  int sides() const;                                         // how many teams have somebody who really fights
  int roundsToWin() const { return toWin_; }
  bool deciding() const { return toWin_ > 0 && std::any_of(std::begin(score_), std::end(score_), [&](int s) { return s >= toWin_ - 1; }); }   // the next round may be the last
  int round() const { return round_; }                        // the first one is 1
  float roundLimit() const { return limit_; }
  // The safe area, see maw.cpp. It keeps its last size until the next round.
  struct Ring { glm::vec2 pos{0}; float radius = 0; };
  bool shrinks() const { return maw_.on; }           // there is one in this round
  const Ring& safe() const { return maw_.now; }
  Ring safeIn(float seconds) const;                          // what will be left of it by then
  float closedIn() const;                                    // seconds until nothing is
  bool outside(glm::vec2 p) const { return shrinks() && glm::distance(p, maw_.now.pos) > maw_.now.radius; }
  bool bitten(const Fighter&) const;                         // loses health now
  float bite() const;                                        // the share of the full health that this takes every second
  bool hunger() const { return limit_ > 0 && phase_ == Phase::Fighting && phaseTime_ > limit_ - kStep / 2; }     // nothing of it is left
  bool matchOver() const { return toWin_ > 0 && bestOf(-1) >= toWin_; }   // stays in RoundOver from then on
  bool clearSight(glm::vec2 a, glm::vec2 b) const;            // no tall wall between two points
  bool roomFor(glm::vec2 p, float radius) const;              // nothing in the way of a body there
  void walk(glm::vec2& p, glm::vec2& vel, float dt, float radius) const;      // as a fighter does, along the walls. For those that are only in the picture
  bool veiled(int team, glm::vec2 from, glm::vec2 to) const;  // a curtain hides one from the other, for everybody but the side that drew it
  bool inBeam(const Fighter& f, glm::vec2 p, float radius = 0) const;   // whether the light in this hand falls that way, walls aside
  bool covers(const Thing& t, glm::vec2 p, float radius = 0) const;     // whether it is in front of this camera, with nothing in between
  bool vivid(const Thing&) const;               // it lights up what is in front of it, see ThingDef::glare
  const Thing* mate(const Thing&) const;        // the portal this one leads to, or null: while there is only one, it leads nowhere
  float switched(const Thing&) const;           // seconds since that light went on or off
  bool litUp(int team, glm::vec2 p) const;                   // whether a camera of this team that is lighting up covers it
  float charging(const Fighter& f) const;                    // how fast its ultimate charges, 1 = as fast as the clock, see BeamDef::charge
  bool reaches(const Fighter& from, const Fighter& to) const;  // no tall wall between them, or not in front of all of the other one
  bool canSee(const Fighter& viewer, const Fighter& target) const; // any part of the target is in view and the viewer isn't blind; fighters only know about opponents they can see or hear
  bool blocked(glm::vec2 a, glm::vec2 b, float radius) const; // swept circle against non-low walls and the border
  void graft(const World& from, int fighter) { fighters_[size_t(fighter)] = from.fighters_[size_t(fighter)], memory_[size_t(fighter)] = from.memory_[size_t(fighter)]; }      // for a picture of another moment with this one as it is now
  const std::vector<Wall>& built() const { return built_; }   // the walls of the things
  // What can be broken (ruin.cpp). Everything stands again when a round begins.
  const std::vector<Piece>& pieces() const { return fixed_->pieces; }
  const std::vector<Damage>& damage() const { return damage_; }                   // in the order of the pieces, without those that are whole
  float whole(int piece) const;                               // the share of its health that is left, 0 = gone
  bool burns(const LightDef&) const;                          // false once what it belongs to is gone
  std::vector<Wall> standing() const;                         // what is left of the walls of the arena
  // Copying a world is cheap: copies share what never changes. Two worlds made and fed alike stay equal to the last bit,
  // which online play relies on. Everything that changes goes through state.cpp, so add new members there too.
  uint32_t checksum() const;
  std::vector<uint8_t> save() const;
  bool load(const std::vector<uint8_t>&);                     // from a world with the same fighters; false and unchanged if it makes no sense
private:
  void play(const Input* byFighter, size_t count);           // one step of the world itself, without what clock.cpp does around it
  struct Fixed { ArenaDef arena; WallMap walls; std::vector<CharacterDef> defs; ShopDef shop; std::vector<LastingDef> lasting;
    std::vector<uint8_t> grid; int gridW = 0, gridH = 0; float gridCell = .5f;     // walkable cells for bot paths
    float gridRoom = 0;                                                            // how much room a cell needs around its middle
    std::vector<Piece> pieces; std::vector<int> firstPiece;                        // firstPiece: of each wall, -1 = nothing breaks it
    ArenaDef loose; WallMap looseMap; std::vector<int> looseFirst;                 // the pieces that are in nobody's way, as walls of an arena of their own
    std::vector<glm::vec2> open; };                                               // the middle of each cell that can be reached from the first spawn
  std::shared_ptr<const Fixed> fixed_;
  std::vector<Fighter> fighters_; std::vector<Projectile> projectiles_;
  std::vector<Lob> lobs_; std::vector<Zone> zones_; std::vector<Echo> echoes_; std::vector<Thing> things_; std::vector<Noise> noises_; std::vector<Board> boards_; std::vector<Orb> orbs_;
  std::vector<Again> late_;
  std::vector<Wall> built_; std::vector<int> builtBy_;       // follows from things_ and crates_: their walls, and the id each belongs to, ~id for a crate
  std::vector<Damage> damage_;
  std::vector<uint8_t> holes_; std::vector<int> cleared_;    // follow from damage_: a bit for each part of each wall that is gone, empty while all stand; cells of the grid that can be walked on since
  bool seated_ = false;
  void rebuild();
  void collapse();                                           // works out what follows from damage_
  Ground ground() const, terrain() const;                    // terrain: without what was built
  std::vector<Event> events_; Phase phase_ = Phase::Countdown; float phaseTime_ = 0; int score_[kTeams]{}; int toWin_ = 0, round_ = 1, ahead_ = 0; float limit_ = 0, rest_ = kRoundOver; uint32_t rng_ = 1;
  bool prizeFits() const;                                // the middle stays safe long enough for one
  int inPrize(const Fighter&) const;                     // stands where it can take the prize
  bool prizes_ = false; Prize prize_;
  bool crated_ = false; std::vector<Crate> crates_; int stowed_ = 0; float nextCrate_ = 0;      // stowed_: how many there were in this round
  bool wild_ = false;                                    // see camps()
  struct Maw { bool on = false; glm::vec2 end{0}; Ring now; } maw_;     // end: where it closes to
  Market market_ = Market::Closed; bool shopped_ = false; int8_t lastWinner_ = -1;    // shopped_: before this round; lastWinner_: the team that won the last one
  struct Ops; friend struct Ops;
  struct Memory {  // per fighter: what does not concern the app
    float buffer[SlotCount]{}, queue[SlotCount]{}; bool held[SlotCount]{}, spent[SlotCount]{};   // queue: seconds a press may still outlast what is in its way
    glm::vec2 wish[kInputSlots]{};                        // where the pointer was when the key of an `onRelease` ability came up
    size_t nextEffect = 0; float dashLeft = 0; glm::vec2 dashVel{0}; Effect dash; uint64_t dashHits = 0; int8_t dashSlot = -1; float castReach = 0; float flinch = 0;
    bool hopQueued = false; float grounded = 0;           // a well timed press waits for the landing; seconds since the last one
    int lastHitBy = -1;
    bool repaid = false;                                  // this cast has hit somebody and got its part of the cooldown back, see AbilityDef::struck
    float vain = 0; uint8_t vainPick = 0;                 // seconds that the last blow still has to meet something, see AbilityDef::missed; 0 = it has, or nobody asks
    uint8_t beat[kInputSlots]{};                          // Verdict of the last press of each key
    int swing = 0;                                        // a bot's: how far off it plays the next beat
    uint8_t order = 0; bool used[kItemKeys]{};            // the last order; keys of items that did something and are still down
    float grow = 0; bool grew = false, chose = false, drafted = false; int goal = 0; uint8_t leapt = 0; bool early = false;   // seconds a press is remembered, keys that are down; the card it jumps to; storeys it leapt from; the cast didn't wait
    bool stocked = false; float chest = 0;                // the chests of the round are out; seconds until the next one
    glm::vec2 dashFrom{0}; float sinceShot = 0, calm = 0, peace = 0, woundRate = 0;
    int8_t nudge = 0; glm::vec2 aimed{0}, boom{0};        // in the hangar: the way the stick is held, and where the aim was; where its last shot was set off
    uint8_t keys = 0; bool clicked = false; uint64_t flown = 0; float series = 0, flit = 0; int nth = 0;      // a swarm: keys that are down; a click that sent somebody off and mustn't sting; the bodies left in this series of changes, and seconds until it is over; seconds a wish to change still waits; the last one of those taken in turn
    float inLight = 0, stride = 0, breath = 0;            // seconds in somebody's beam; metres since the last step, seconds until the next breath
    // bot
    BotLevel level = BotLevel::Normal;
    int target = -1, dodged = 0; float think = 0, seenAge = 0, aimError = 0, lead = 1, strafe = 1, strafeTime = 0, pathTime = 0;
    float evade = 0, stuckTime = 0, want = 1; glm::vec2 seenPos{0}, seenVel{0}, evadeDir{0}, waypoint{0}, stuckPos{0}, heading{0};
    int task = -1, taskPick = 0, arm = 0; float taskTime = 0; glm::vec2 taskAim{0};   // a move that has to be chosen or placed first; the weapon it wants
    float called = 0; glm::vec2 calledTo{0};              // seconds it still follows the call of a teammate, and where that was
    float perched = 0;                                    // seconds on the card so far
    bool shy = false;                                     // looks away until the madness is gone
    bool visible = false; float lost = 0; int avoided = 0, pick = 0; bool attack = false, skill = false, hopping = false, dashIn = false, dashOut = false;
  };
  std::vector<Memory> memory_; std::vector<Event> pending_;
  // Time. Only while somebody with a clock is in the fight, and only during a round. Steps are counted in tick_.
  struct Bars { int owner = -1; bool busy = false; int first = -1; };            // what stands in the way of windows and seconds, see timely(): whose window is open, whether another one can't be, the first step that is known of
  struct Moment { std::vector<Input> in; uint32_t before = 0, after = 0; Bars bars; };      // what the players and bots pressed in a step; the random numbers at its start, and once all had made up their minds
  struct Chapter { int first = 0; std::shared_ptr<const World> at; std::vector<Moment> moments; };        // some steps, and the world before the first of them. Null = it has to be worked out from the chapter before
  struct Passage { int tick = 0; int seat = -1; Fighter body; Memory mind; std::vector<Projectile> shot; };      // from outside of time: after this step somebody is as it says here, whatever has happened, or a shot is there
  // Live: the usual. Then: behind a window. Again: the same presses once more, from a changed past up to the present.
  enum class Course : uint8_t { Live, Then, Again } course_ = Course::Live;
  static constexpr int kChapter = 30;
  int tick_ = 0;
  std::vector<std::shared_ptr<const Chapter>> chapters_;
  std::vector<Passage> passages_;                       // of what goes on now, in their order
  Window window_; bool wanted_ = false;                 // wanted_: somebody opens one in this step
  std::shared_ptr<World> then_, again_;
  Moment said_;                                         // of the last step
  const Moment* script_ = nullptr;                      // of a step that is played again
  bool stepping_ = false;                               // in the middle of play()
  Bars bars() const;
  bool clocked() const;
  const Moment* moment(int tick) const;
  static World& own(std::shared_ptr<World>&);           // to write to: a copy if somebody else has it as well
  void chapter();
  void tide(const Input* byFighter, size_t count, const std::vector<glm::vec2>& before);
  void forget();                                        // the past, and whatever goes on with it
  static void thoughts(Memory& to, const Memory& from);
  std::unique_ptr<World> bare() const;                  // without any of this
  std::shared_ptr<World> recall(int tick) const;        // the world before that step, or null
  void retell(const World& changed);                    // this is what has happened after all
  std::vector<int> made_;                               // things each fighter has thrown so far
  int newId(int owner);                                 // counted per owner, so what one player does never renames what another one threw
  template <class Archive> static bool all(Archive&, World&);
  template <class Archive> static void mind(Archive&, Memory&);
  bool sane() const;
};
// What still stands of an arena, for things that only exist in the picture, such as the stones of a wall that fell.
class Obstacles {
public:
  void take(const ArenaDef&, std::vector<Wall> walls);
  const std::vector<Wall>& walls() const { return left_.walls; }
  bool stops(glm::vec2 from, glm::vec2 to, float radius, bool low, glm::vec2& normal) const;      // low: low walls are in the way as well
private:
  ArenaDef left_; WallMap map_;
};
float distanceTo(const Wall&, glm::vec2);                    // metres from its edge, less than 0 = inside
}
