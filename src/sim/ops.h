#pragma once
#include "collide.h"
#include "sim.h"
// The rules of a step. Internal to vor_sim.
namespace vor {
struct World::Ops {
  struct PendingHit { int attacker, victim, slot; glm::vec2 dir; Effect effect; bool bite = false, exact = false, ground = false, head = false; };   // bite: of a lasting effect, which nobody staggers from; exact: as much as it says, whoever deals and takes it; ground: of whatever burns or lies there, which nobody can answer
  World& w;
  std::vector<PendingHit> hits{};
  int item = -1;                                 // whose effects are being done just now
  std::vector<Projectile> rolls{};               // what was knocked away in this step
  struct Shot { int owner, id; enum Ends { Missed, Struck, Hit } end; };      // for Trick::Streak. Struck: something that isn't an opponent, which neither counts nor ends it
  std::vector<Shot> shots{};
  std::vector<std::pair<int, int>> exposed{};    // for Trick::Expose: who has left a stack on whom in this step
  bool solid = false;                            // a wall has been finished in this step

  float random();                       // 0..1
  float random(float lo, float hi) { return lo + (hi - lo) * random(); }
  Event& emit(EventKind, const Fighter&, glm::vec2 dir, int slot = -1);
  bool canHit(int team, const Fighter& target) const;
  bool sees(glm::vec2 a, glm::vec2 b) const { return !w.blocked(a, b, .02f); }

  void face(Fighter&, glm::vec2 dir, float rate);
  void faceEnemy(Fighter&);
  void toHome(Fighter&);
  void resetRound(std::vector<Event>& out);

  void control(Fighter&, const Input&);  // timers, buffer, casting, movement
  void startCast(Fighter&, int slot, const Input&, int hops = 0, int pick = -1);   // pick: this choice, whatever the key would do
  void hop(Fighter&, const Input&, bool pressed);   // chaining leaps
  void shootInLeap(Fighter&, const Input&);         // the other weapon, see AbilityDef::inLeap
  void tally(Fighter&);                             // one more attack, for Trick::Count
  bool gives(const Fighter&, int slot) const;       // whether the move that is going on makes way for this one
  void breakOff(Fighter&);                          // ends a cast; what it cost comes back if nothing has come of it yet
  void fireEffects(Fighter&);
  void fire(Fighter&, const Effect&);
  void endDash(Fighter&);
  void rage(Fighter&);                              // the meter over time
  void enrage(Fighter&, float damage);              // and with every hit dealt
  void load(Fighter&);                              // reloading
  void cool(Fighter&);                              // guns that get hot
  void fill(Fighter&);                              // every gun, at once
  void move(Fighter&, const Input&, bool canAct);
  void equip(Fighter&);
  void turn(Fighter&, const Input&);                // through the choices
  void draw(Fighter&, int now, int old);             // another weapon
  bool cycle(Fighter&, int slot, int by);           // to the next choice that is there
  void aid(Fighter&, const Effect&, int def = -1, int rarity = 0);   // def: the character the effect belongs to, if it isn't the fighter's own
  void find(Fighter&, const Effect&, int rarity);
  bool spend(Fighter&);                             // what the cast uses up. False if something it needs is gone by now
  void glide(Fighter&, const Input&);               // out of a rift and down to the ground (glide.cpp)
  void steer(const Fighter&, Input&);               // a bot's part in that
  // Cards
  void gather(Fighter&);                            // the deck to start the match with
  void shuffle(Fighter&);                           // for a new round
  int another(const Fighter&, int slot, const uint8_t* not_ = nullptr, int count = 0);   // a random one that fits; slot -1 = for any
  void drawCard(Fighter&);
  void discard(Fighter&, uint8_t code, bool used);
  void cards(Fighter&, const Input&);
  void foothold(Fighter&, const Input&);
  void grow(Fighter&, const Input&);                // shots that stay in the air
  Thing* hanging(const Fighter&, int id) const;
  void play(const Fighter&, Input&);                // a bot's part in all of this
  void direct(const Fighter&, Input&);              // and in moving pieces and pressing a key again
  void perch(Fighter&);                             // stands on one, for as long as it is there
  void become(Fighter&, int def, float lasts);
  void summon(Fighter&, const Effect&);
  void summon(Fighter&, const Effect&, int nth);
  const Fighter* quarry(const Fighter& self, const Fighter& owner);
  void dismiss(Fighter&, bool given = false);        // a creature leaves; given: up for something else
  // Items
  void trade(Fighter&, uint8_t order);
  void openShop();
  void closeShop();
  void forge(Fighter&), furnish(Fighter&);                         // a bot goes shopping
  std::vector<float> taste(const Fighter&);         // how much it likes each item
  std::vector<int> lacks(const Fighter&) const;     // what is missing for the fusions it has a part of
  void offer(Fighter&);                             // the choices of a draft
  int suited(const Fighter&);                       // among them, or -1 to keep what it has
  void items(Fighter&, const Input&, bool canAct);  // waits, health that comes back, keys
  void trigger(Fighter&, When, int other = -1, int slot = -1);     // slot: of the ability that did it
  void release(Fighter&, int place, glm::vec2 aim, int other);     // the power of one of them
  void perform(Fighter&, const Effect&, glm::vec2 aim, int as = -1, uint8_t with = 0);     // as, with: the slot and the choice it counts for
  int trick(const Fighter&, Trick) const;           // the place of the best item with this trick, or -1
  static constexpr float kLunged = 10;              // what Fighter::lunged starts with: longer than any quest asks for
  void strive(Fighter&, Quest, float amount, float with = 0);      // somebody did something that a quest may ask for; with: how far away, or the lasting effect
  Fighter* mark(const Fighter&, glm::vec2 aim, float range);   // the opponent it can see that is closest to the aim
  void tricks(Fighter&, const Input&);              // what goes on in every step
  bool pull(Fighter&, int place, glm::vec2 aim);    // the key of a trick. False if there is nothing to do, and then it costs nothing
  void again(const Fighter&, const Effect&);        // remembers an attack for later
  void twice(const Fighter&, const Effect&);        // and an ability
  void late();
  // What fused items do (relics.cpp)
  Thing* made(const Fighter& f, int place) { return const_cast<Thing*>(w.relic(f, place)); }
  void begin(Fighter&, int place, int other);       // their power has gone off
  void mimic(Fighter&, const Effect&);              // the copy makes the same attack
  bool ashore(Fighter&, int place);                 // back into the world
  void relic(Thing&);                               // a step of what one of them has put there
  void lands(Fighter& by, Fighter& victim, float did, bool weapon, bool strikes, glm::vec2 dir, std::vector<PendingHit>& more);      // after every blow. strikes: of a weapon or an ability, not of an item
  float die(Fighter&, int slot, int pick);          // rolls it; what the wait becomes
  void reap(Fighter& by);                           // somebody was taken down
  void streaks();
  void earn(Fighter&, int gold, glm::vec2 where);   // where: what it is paid for
  void hatch(Fighter&, int place);                  // an egg, which is gone then
  void won(int team);
  int saved(const Fighter&) const;                  // the place of an item that would keep it alive now, or -1
  void press(const Fighter&, Input&);               // the keys of a bot
  void level(const Fighter&, Input&);               // a bot with eyes: how steeply it aims, and whether down the sights
  // Music (song.cpp)
  void keepTime(Fighter&, const Input&);            // the clock, notes that go by, and a run that fades
  void openSong(Fighter&, int slot, int pick);
  void playKey(Fighter&, int key, bool pressed, const Input&);   // one of the three while a song is on
  void sing(Fighter&, const std::vector<Effect>&, float strength, glm::vec2 aim);
  void chord(Fighter&, glm::vec2 aim);              // the last one
  void silence(const Fighter&);
  void closeSong(Fighter&, bool apart = false);     // apart: hardly a note of it was hit
  void falter(Fighter&);                            // a mistake
  void leak(Fighter&, float wind);                  // and what it lets out of the organ. The song may be over after it
  void inTime(Fighter&, uint8_t verdict, int slot);
  void accompany(const Fighter&, Input&);           // a bot's part in that
  bool idles(const Fighter&) const;
  // Things
  void place(Fighter&, const Effect&);
  Thing* put(const Fighter& owner, int kind, glm::vec2 pos, float angle, int slot, int from = -1, int def = -1);   // def: whose kind of thing it is, if it isn't the owner's
  void prompt(Fighter&, const Effect&);             // sets the fighter's own things off
  void things();
  void live(Thing&, std::vector<Thing>& fresh);
  void spring(Thing&, int by);
  void goOff(Thing&, const Effect&);
  bool useful(const Thing&, const Fighter&) const;
  void stock();                                     // the chests that turn up by themselves
  glm::vec2 anywhere(float radius, const Fighter* near = nullptr);
  int roll(const float* weights, int count);
  bool strike(Thing&, const Fighter& by, float damage, glm::vec2 at, glm::vec2 dir);   // false if there was nothing to hurt
  glm::vec2 nearest(const Thing&, glm::vec2 p) const;   // the point of it that is closest
  void mirror(Projectile&);
  // The weapon itself (blade.cpp)
  void met(const Fighter& f) { w.memory_[size_t(f.id)].vain = 0; }   // its blow was not for nothing, see AbilityDef::missed
  void charge(Fighter&, const Input&, bool canAct);  // held to gather strength
  float parry(Projectile&, glm::vec2 from, glm::vec2 to);   // sends an opponent's shot back; the part of the way it went until then, or 1
  bool parry(Lob&);
  const Fighter* guarding(glm::vec2 p, glm::vec2 way, int team) const;   // whoever would send back a shot that is there
  bool drag(Projectile&);                           // bent by what pulls. True if it was swallowed
  void recall(Fighter&);
  bool roam(Projectile&, float distance);           // the thrown weapon on its way out and around; false when it is gone
  void returning(Projectile&);
  void beam(Fighter&, const Input&);
  void rays(const Thing&, const Effect&);
  const Effect* homing(int def) const;              // the way the weapon of this character comes back
  void burst(const Projectile&, int struck);
  void beams();
  // Objects of the arena that break (ruin.cpp)
  static void number(Fixed&);
  struct Blow { Force force = Force::None; float wreck = 1; int by = -1, slot = -1; };
  Blow blowOf(const Effect&, int by, int slot) const;
  bool batter(int piece, const Blow&, float damage, glm::vec2 at, glm::vec2 dir);     // false if that does nothing to it
  void batterWall(int wall, const Blow&, float damage, glm::vec2 at, glm::vec2 dir);
  template <class Share> void batterAll(glm::vec2 c, float reach, const Blow&, float damage, Share&&);
  void blast(glm::vec2 c, float reach, const Blow&, float damage);
  void swing(glm::vec2 c, glm::vec2 dir, float reach, float halfAngle, const Blow&, float damage);
  // Crates (crates.cpp)
  void crates();
  bool stow(bool first);                            // puts one somewhere, if it finds a place. first: before the round
  bool smash(Crate&, const Blow&, float damage, glm::vec2 at, glm::vec2 dir);
  void smashBuilt(int built, const Blow&, float damage, glm::vec2 at, glm::vec2 dir);      // if that wall is one
  const Crate* crateFor(const Fighter& bot, float radius) const;
  void ram(Fighter&, glm::vec2 from);               // a dash that hits whatever it meets, after a step of it
  void brush(glm::vec2 from, glm::vec2 to, float radius, const Blow&, float damage, float height = 0);
  // The sheathed blade (sheath.cpp)
  void reap(Fighter&, const Effect&);
  void answer(Fighter&, const Fighter& to);         // strikes back at whoever ran into it
  void scheme(const Fighter&, Input&);              // a bot's part in this, and in the boulders
  // Boulders (boulders.cpp)
  void knock(Thing&, int slot, glm::vec2 dir);      // sends it rolling
  void bat(Fighter&, const Effect&);                // those in the way of a blow
  bool nudge(Projectile&, Thing& with, glm::vec2 dir);   // a shot of its owner runs into it. True if the shot goes on
  void ring(Fighter&, const Effect&);
  void haul(Fighter&);                              // the way of a dash that carries
  // A long body (coil.cpp)
  float gait(Fighter&);                             // how fast anybody runs just now
  void crawl(Fighter&, const Input&, bool canAct);  // takes the place of move()
  void coil(Fighter&);                              // the body follows and hurts whoever touches it
  void uncoil(Fighter&);                            // lies down behind the head, for want of a way it took
  void blow(Fighter&);                              // its storm
  void drag(Fighter&);                              // pulls opponents to the head
  void drop(glm::vec2 pos, float worth);            // an orb
  void orbs();
  void slither(const Fighter& self, const Fighter& foe, Input&);     // a bot with such a body
  // A ship that is rebuilt on the way (hangar.cpp)
  void hangar(Fighter&, const Input&);              // takes the place of control() while it is in there
  void dock(Fighter&);                              // goes in
  void fit(Fighter&, int which);                    // builds one in
  void launch(Fighter&);                            // sets out for the chosen place
  void heading(Fighter&, const Input&);
  void detonate(Fighter&, const Effect&);
  void seek(Projectile&);
  void choose(const Fighter&, Input&);              // a bot in the hangar
  void pilot(const Fighter& self, const Fighter& foe, Input&, bool sight);     // and a bot that only shoots to the left and to the right
  // A swarm (swarm.cpp)
  void tougher(Fighter&, float before, bool well);
  void muster(Fighter&);                            // the bodies it starts with
  void swarm(Fighter&, Input&);                     // its own keys, before control()
  void unhatched(Fighter&, const Input&);           // takes the place of control() while it has no body
  static constexpr float kHatching = .5f;           // seconds until a new body can do anything, or be hurt
  bool hatch(Fighter&, glm::vec2 at, float enter);
  void emerge(Fighter&);
  void lunge(Fighter&, const AbilityDef&);
  glm::vec2 darting(const Fighter&) const;          // how fast it moves because of that
  void company(Fighter&);                           // which of the others come along
  glm::vec2 sheltered(glm::vec2) const;
  glm::vec2 around(glm::vec2, const Fighter& body) const;
  void fly(Fighter&, Fighter& to, bool dead);       // changes places
  void fallen(Fighter&);                            // the body it flew is dead
  void slip(Fighter&);
  void dread();                                     // who has seen which body, and how the swarm around somebody wears them down
  void startle(Fighter& victim, const Fighter& body, const Fighter& owner, const Effect&, int slot, glm::vec2 dir);
  Input attend(const Fighter& self, const Fighter& owner);           // what a body does that nobody flies
  void lead(const Fighter& self, const Fighter& foe, Input&, bool sight);     // a bot
  // Time (clock.cpp)
  void skip(Fighter&, float seconds, int by);       // is thrown ahead in time
  void later(Fighter&, const Input&);               // takes the place of control() until then
  void clockwork(Fighter&, const Input&);           // its own waits, before control()
  void openWindow(Fighter&);
  Fighter* other(const Fighter&);                   // the seat of its second self
  void part(Fighter&, const Effect&);               // becomes two
  void decide(Fighter&, glm::vec2 aim);             // and one again: the one that the pointer is closer to
  void decide(Fighter&, bool second);
  bool spared(Fighter&);                            // falls, but there is another one of it
  void borrow(Fighter&, const Effect&);
  void giveBack(Fighter&);                          // the one from the future leaves
  void noteShot(Fighter&);
  void retrace(Fighter&);                           // and its moves are repeated
  void rehearse(Fighter&, const Effect&);
  void enact(Fighter&);
  void still(Fighter&, const Effect&);
  bool stops(Projectile&), stops(Lob&);             // it hangs in a bubble
  bool holds(uint8_t& caught, uint8_t& met, int owner, int team, int slot, glm::vec2 pos, glm::vec2 way);
  Fighter* twin(Fighter&);                          // a second body, the same in everything, that isn't in the world yet
  void lapse(Fighter&, float share, bool never);
  Input allowed(const Fighter&, Input) const;       // what is left of its keys
  static glm::vec2 mirrored(glm::vec2 v, glm::vec2 axis) { return axis * (2 * glm::dot(v, axis)) - v; }
  static Input reflected(const Fighter&, const Input&, glm::vec2 axis);
  Input lent(const Fighter& self, const Fighter& owner);      // what the one from the future does
  void wind(const Fighter&, Input&);                // a bot
  Input decided(const Fighter&);                    // everything a bot presses
  // Madness (court.cpp)
  void court();                                     // who looks at whom
  void madden(Fighter&, const Fighter& by, float much);
  void gauge(Fighter&);                             // shows how mad it is as a lasting effect
  void wake(Fighter&);                              // the third act is over
  void script(Fighter&, const Effect&);             // opens the list
  void shelve(Fighter&);                            // and closes it with nothing chosen
  void prescribe(Fighter&, int slot);               // one was chosen
  void offScript(Fighter&, int slot);               // begins to do something: is that what it may not do?
  void behold(const PendingHit&);                   // a blow against a mask
  void chorus(Fighter&, const Effect&);
  void doubt(const Fighter&, Input&);               // a bot that sees such a one
  void preside(const Fighter& self, const Fighter& foe, Input&);     // and a bot that is one
  // A clapper on a chain (bell.cpp)
  void hang(Fighter&);                              // at rest in front of its owner
  void chain(Fighter&, const Input&);               // a step of it
  void orbit(Fighter&, const Input&, bool canAct);  // takes the place of move() while it is stuck somewhere
  void unmoor(Fighter&);                            // pulls it out again, and goes on with the speed there was
  void clapper(Fighter&, const Effect&);            // one of the abilities that need it
  void ringAll(Fighter&, glm::vec2 from, glm::vec2 to);      // whom and what it hits on this way
  glm::vec2 clang(Fighter&, glm::vec2 to);          // goes there, or as far as the next wall
  void endToll(Fighter&, bool early);
  void toll(const Fighter&, Input&);                // a bot that swings one
  // Portals and the like (warp.cpp)
  void bring(Fighter&, glm::vec2 to, int by, int slot, const std::string& fx, bool on);   // on: it goes on with what it was doing
  void portals();
  bool leaving(int through, glm::vec2 pos, float more) const;
  glm::vec2 exit(const Fighter&, const Thing& in, const Thing& out) const;
  float portalAhead(const Projectile&, float distance) const;
  void passPortal(Projectile&);
  bool loose(const Thing&) const;
  void collect(const Projectile&);
  void change(Fighter&, Fighter&, int slot, const std::string& fx);
  void change(Fighter&, Thing&, int slot, const std::string& fx);
  // Pieces and squares
  void command(Fighter&, const Input&);             // orders for the pieces
  void ride(Thing&);
  void squares(int owner, int team, int slot, glm::vec2 pos, const Effect&);
  bool board(Board&);
  bool rebound(Projectile&, glm::vec2 normal);      // off a wall
  void settle(const Projectile&);                   // leaves its thing where it comes to rest
  // Lasting effects
  void inflict(Fighter&, int kind, int stacks, float time, float power, int by, int slot, DamageType = DamageType::Magical);   // time 0 = as long as the kind says
  void inflict(Fighter&, const Apply&, int by, int slot, DamageType = DamageType::Magical);
  void wear(Fighter&);
  void cure(Fighter&);                              // of all of them
  void cleanse(Fighter&);                           // of the harmful ones
  void sum(Fighter&);                               // what they add up to
  // Noise
  void noise(const Fighter& who, glm::vec2 pos, float reach, float loud, bool body);
  void listen();
  const Noise* heard(const Fighter& self, int owner, const Noise* before = nullptr) const;   // before: the one that came before that
  void separate();
  static void spend(Projectile&);                   // what it lost on its way so far is gone for good, wherever it goes from here
  bool advance(Projectile&, float distance);  // false when it is spent
  float struck(const Projectile&, const Fighter&, glm::vec2 from, glm::vec2 dir) const;   // of a shot with a height: 0 = it misses, 1, or 2 for the head
  bool fly(Lob&);
  bool burn(Zone&);
  bool retrace(Echo&);
  void bleed(Fighter&);
  void applyHits();
  void deaths();
  // The safe area (maw.cpp)
  void hunger();                                    // closes it and bites whoever is outside
  bool haven(const Fighter&, glm::vec2& to, bool& hurry) const;     // a bot's part in that
  void rounds();
  void prize();                                     // see PrizeDef
  bool prizeCalls(const Fighter& bot, glm::vec2& to) const;
  void ping(Fighter&, bool help, glm::vec2 at);
  void knell();
  float strides(Fighter&);
  void animate(Fighter&, float dt);

  static void buildGrid(Fixed&);
  glm::vec2 waypoint(glm::vec2 from, glm::vec2 to, float radius) const;
  int favourite(const Fighter&, float dist);
  void fence(const Fighter&, Input&);               // a bot's part in charging, throwing, pulling itself along and sending shots back
  void plan(const Fighter& self, const Fighter& foe, float dist, bool sight);
  Input think(const Fighter&);
  Input serve(const Fighter&);                      // what a creature does
  // Wild creatures (wild.cpp)
  void settleCamps();                               // seats for all of them
  void lurk(Fighter&);                              // one that isn't there: comes back once its whole group has been gone for long enough
  void graze(Fighter&);                             // one that is: gets its health back while nobody is about
  const Fighter* prey(const Fighter&);              // whom it goes for, or null
  glm::vec2 stroll(const Fighter&);                 // where it goes otherwise
  void bounty(const Fighter& killed);               // what whoever killed it gets for it
  void spoils(Fighter&, int gold, glm::vec2 where); // gold, or a little health where it is worth nothing
  float worthwhile(const Fighter& bot, const Fighter& wild) const;   // metres that a bot counts on top of the way there; below zero: not at all
  void spare(const Fighter&, Input&) const;         // a bot keeps its best for real opponents
};
}
