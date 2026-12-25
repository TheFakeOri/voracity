#pragma once
#include "collide.h"
#include "sim.h"
// The rules of a step. Internal to vor_sim.
namespace vor {
struct World::Ops {
  struct PendingHit { int attacker, victim, slot; glm::vec2 dir; Effect effect; };
  World& w;
  std::vector<PendingHit> hits{};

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
  void startCast(Fighter&, int slot, const Input&, int hops = 0);
  void hop(Fighter&, const Input&, bool pressed);   // chaining leaps
  void fireEffects(Fighter&);
  void fire(Fighter&, const Effect&);
  void endDash(Fighter&);
  void rage(Fighter&);                              // the meter over time
  void enrage(Fighter&, float damage);              // and with every hit dealt
  void load(Fighter&);                              // reloading
  void move(Fighter&, const Input&, bool canAct);
  void separate();
  bool advance(Projectile&, float distance);  // false when it is spent
  bool fly(Lob&);
  bool burn(Zone&);
  bool retrace(Echo&);
  void bleed(Fighter&);
  void applyHits();
  void deaths();
  void rounds();
  void animate(Fighter&, float dt);

  static void buildGrid(Fixed&);
  glm::vec2 waypoint(glm::vec2 from, glm::vec2 to, float radius) const;
  Input think(const Fighter&);
};
}
