// What a controller does to the input of the game: presses, dead zones, menus, changing between devices, and the aim of the right stick.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <GLFW/glfw3.h>
#include "app/bindings.h"
#include "app/gamepad.h"
#include "app/input.h"
#include "app/mathx.h"
#include "app/pad_aim.h"
using namespace vor;
namespace {
int failures = 0;
void check(bool ok, int line, const char* what) { if (!ok) ++failures, std::printf("  line %d: failed: %s\n", line, what); }
#define CHECK(x) check((x), __LINE__, #x)
constexpr float kFrame = 1.f / 60;
PadState with(Pad b) { PadState s; if (b == Pad::LT) s.lt = 1; else if (b == Pad::RT) s.rt = 1; else s.buttons[size_t(b)] = true; return s; }
PadState sticks(glm::vec2 left, glm::vec2 right) { PadState s; s.left = left, s.right = right; return s; }

void presses() {
  InputLayer in;
  for (const Pad b : {Pad::A, Pad::Left, Pad::LT, Pad::RT}) {
    in.pad(with(b), kFrame);
    CHECK(in.padPressed(b) && in.padDown(b) && in.padded());
    in.endFrame();
    in.pad(with(b), kFrame);
    CHECK(!in.padPressed(b) && in.padDown(b));         // held, not pressed again
    in.releaseAll();
    in.pad(with(b), kFrame);
    CHECK(!in.padPressed(b) && !in.padDown(b));        // the press that closed a menu does not go on in the fight
    in.pad({}, kFrame);
    in.pad(with(b), kFrame);
    CHECK(in.padPressed(b) && in.padDown(b));
    in.pad({}, kFrame), in.endFrame();
    CHECK(!in.padDown(b));
  }
  PadState half;                                       // a trigger that trembles around the point where it goes off fires once
  int shots = 0;
  for (const float pull : {.2f, .36f, .30f, .36f, .28f, .4f, .1f}) half.rt = pull, in.pad(half, kFrame), shots += in.padPressed(Pad::RT), in.endFrame();
  CHECK(shots == 1);
}
void ready() {
  InputLayer in;
  in.pad(with(Pad::Y), kFrame);
  CHECK(in.readied() && !in.confirmed() && !in.back());
  in.endFrame(), in.pad(with(Pad::Y), kFrame);
  CHECK(!in.readied());                                // once for each press
  in.pad({}, kFrame), in.endFrame();
  in.key(GLFW_KEY_R, true);
  CHECK(in.readied() && !in.confirmed());
}
void deadZones() {
  InputLayer in;
  in.pad(sticks({.12f, -.1f}, {.15f, 0}), kFrame);
  CHECK(in.leftStick() == glm::vec2(0) && in.rightStick() == glm::vec2(0) && !in.padded());        // a worn stick is nobody playing
  in.pad(sticks({0, 1}, {.97f, 0}), kFrame);
  CHECK(std::abs(glm::length(in.leftStick()) - 1) < 1e-4f && std::abs(in.rightStick().x - 1) < 1e-4f);
  in.pad(sticks({.8f, .8f}, {0, 0}), kFrame);
  CHECK(glm::length(in.leftStick()) <= 1.0001f);       // diagonals are no faster
}
void menus() {
  InputLayer in;
  int steps = 0;
  for (int i = 0; i < 60; ++i) {                       // held for a second
    in.pad(sticks({0, 1}, {}), kFrame);
    steps += in.way().y;
    CHECK(in.way().x == 0);
    in.endFrame();
  }
  CHECK(steps >= 5 && steps <= 7);
  in.pad({}, kFrame), in.endFrame();
  CHECK(in.way() == glm::ivec2(0));
  in.pad(with(Pad::Left), kFrame);
  CHECK(in.way() == glm::ivec2(-1, 0));
  in.endFrame();
  in.pad(with(Pad::A), kFrame);
  CHECK(in.confirmed() && !in.back() && in.anyPressed());
  in.endFrame(), in.pad(with(Pad::B), kFrame);
  CHECK(in.back() && !in.confirmed());
  in.endFrame(), in.key(GLFW_KEY_W, true);
  CHECK(in.way() == glm::ivec2(0, -1) && !in.padded());
}
void devices() {
  InputLayer in;
  in.mouse({100, 100});
  CHECK(in.mouseMoved() && !in.padded());
  in.endFrame(), in.pad(with(Pad::X), kFrame);
  in.mouse({140, 100});
  CHECK(in.padded() && !in.mouseMoved());              // still playing with the controller
  in.pad({}, 1.f);
  in.mouse({143, 101});
  CHECK(in.padded() && !in.mouseMoved());              // somebody knocked against the table
  in.mouse({170, 101});
  CHECK(!in.padded() && in.mouseMoved());
  in.pad(with(Pad::RT), kFrame);
  CHECK(in.padded() && !in.padLost());
  in.padGone();
  CHECK(in.padLost() && !in.padded() && !in.padDown(Pad::RT));
  in.endFrame();
  CHECK(!in.padLost());
}
// Steam may type and click along with the controller, a moment before or after. A real key press later on still counts.
void echoes() {
  InputLayer in;
  in.pad(with(Pad::B), kFrame);
  in.key(GLFW_KEY_ESCAPE, true), in.button(0, true);
  CHECK(!in.keyPressed(GLFW_KEY_ESCAPE) && !in.buttonPressed(0) && in.padded());
  in.key(GLFW_KEY_ESCAPE, false), in.button(0, false), in.endFrame();
  in.pad({}, .3f), in.endFrame();
  in.button(0, true), in.key(GLFW_KEY_ENTER, true);
  in.pad(with(Pad::RT), kFrame);
  CHECK(!in.buttonDown(0) && !in.keyDown(GLFW_KEY_ENTER) && in.padPressed(Pad::RT));
  in.key(GLFW_KEY_F3, true);
  CHECK(in.keyPressed(GLFW_KEY_F3));
  in.button(0, false), in.key(GLFW_KEY_ENTER, false), in.endFrame();
  for (int i = 0; i < 30; ++i) in.pad(sticks({0, 0}, {1, 0}), kFrame), in.endFrame();      // a stick that is held blocks nobody
  in.key(GLFW_KEY_ESCAPE, true);
  CHECK(in.keyPressed(GLFW_KEY_ESCAPE) && !in.padded());
}
// The game and the helper beside Steam may see the same controller, or only one of them does.
void choosing() {
  const auto one = [](const char* name, PadState s) { PadReport r; r.there = r.usable = true, r.state = s; std::snprintf(r.name, sizeof r.name, "%s", name); return r; };
  Pads none{}, quiet{}, busy{}, emulated{};
  quiet[0] = one("Pad", {}), busy[0] = one("Pad", with(Pad::A)), emulated[2] = one("Steam", with(Pad::A));
  PadChoice c;
  CHECK(!c.choose(none, none, kFrame) && !c.changed());
  const PadReport* p = c.choose(none, busy, kFrame);                       // what happens when Steam keeps the controller from the game
  CHECK(p && p->state.active() && c.changed());
  p = c.choose(quiet, busy, kFrame);
  CHECK(p && p->state.active() && !c.changed());
  p = c.choose(busy, quiet, kFrame);                                       // a moment apart is nothing to change for
  CHECK(p && !p->state.active() && !c.changed());
  for (int i = 0; i < 40; ++i) p = c.choose(emulated, quiet, kFrame);      // only what Steam makes of it does anything
  CHECK(p && !std::strcmp(p->name, "Steam"));
  CHECK(!c.choose(none, none, kFrame) && c.changed());
  Pads two = quiet;
  two[3] = one("Second", with(Pad::X));
  p = c.choose(two, none, kFrame);
  CHECK(p && !std::strcmp(p->name, "Second"));                             // whoever presses something plays
}
void shared() {
  SharedPads s;
  Pads in{}, out{};
  CHECK(!s.read(out));
  in[5].there = in[5].usable = true, in[5].state = with(Pad::RT);
  s.write(in);
  CHECK(s.read(out) && out[5].usable && out[5].state.rt == 1 && !out[4].there);
  s.version = 3;                                                           // whoever writes was stopped halfway
  CHECK(!s.read(out));
}
glm::vec2 settle(PadAim& a, PadAim::Want w, const std::vector<PadAim::Foe>& foes, int frames = 40) { glm::vec2 p(0); for (int i = 0; i < frames; ++i) p = a.update({0, 0}, w, foes, kFrame); return p; }
void aim() {
  PadAim a;
  PadAim::Want w;
  w.stick = {1, 0}, w.reach = 9;
  CHECK(glm::distance(settle(a, w, {}), glm::vec2(9, 0)) < .05f);          // all the way is as far as the ability goes
  w.stick = {.5f, 0};
  const float middle = settle(a, w, {}).x;
  CHECK(middle > 4 && middle < 6);
  // Let go: for as long as a thumb takes the point stays about where it was, also for an ability that starts when its button comes up.
  w.stick = {1, 0};
  settle(a, w, {});
  for (const float back : {.6f, .2f, .05f}) w.stick = {back, 0}, a.update({0, 0}, w, {}, kFrame);
  w.stick = {0, 0};
  CHECK(settle(a, w, {}, 6).x > 6);
  w.reach = 0;
  CHECK(settle(a, w, {}, 2).x > 6);
  // Without the right stick the fighter looks where it runs, after a moment.
  w.move = {0, -1};
  CHECK(settle(a, w, {}, 6).y > -1);
  const glm::vec2 run = settle(a, w, {}, 90);
  CHECK(run.y < -1 && std::abs(run.x) < .3f);
  CHECK(a.look() == glm::vec2(0));
}
void help() {
  const std::vector<PadAim::Foe> foe{{{8, .8f}, .45f}};
  PadAim::Want w;
  w.stick = {1, 0};
  const auto error = [&](glm::vec2 p) { return std::abs(wrapAngle(angleOf(p) - angleOf(foe[0].pos))); };
  PadAim with, without, placing, far;
  const float before = std::atan2(.8f, 8.f);
  CHECK(error(settle(with, w, foe)) < before * .75f);
  w.help = false;
  CHECK(std::abs(error(settle(without, w, foe)) - before) < 1e-3f);
  w.help = true, w.exact = true, w.reach = 5;
  CHECK(glm::distance(settle(placing, w, foe), glm::vec2(5, 0)) < .05f);   // a wall goes where the player wants it
  w = {}, w.stick = {0, 1};
  CHECK(std::abs(settle(far, w, foe).x) < 1e-3f);                          // nothing pulls from the side
  // Sweeping across somebody moves the aim steadily, without a jump or a step back.
  PadAim sweep;
  float last = -10, most = 0;
  for (int i = 0; i <= 600; ++i) {
    const float angle = .6f - 1.2f * float(i) / 600;                       // of the stick, towards smaller x/y angles
    w.stick = {std::cos(angle), std::sin(angle)};
    const glm::vec2 p = sweep.update({0, 0}, w, {{{8, 0}, .45f}}, kFrame);
    const float now = -std::atan2(p.y, p.x);
    if (i > 0) { CHECK(now >= last - 1e-4f); most = std::max(most, now - last); }
    last = now;
  }
  CHECK(most < .012f);
}
// Abilities with a place of their own start at a sensible spot, and then the stick moves it.
void spots() {
  const std::vector<PadAim::Foe> foe{{{3, 3}, .45f}};
  PadAim::Want w;
  w.way = PadAim::Way::Spot, w.held = true, w.reach = 6, w.id = 1;
  PadAim a;
  a.reset({0, 1});
  CHECK(glm::distance(settle(a, w, foe, 1), foe[0].pos) < .01f);           // a tap goes to the opponent
  CHECK(glm::distance(settle(a, w, {}, 60), foe[0].pos) < .01f);           // and stays there, whoever comes and goes
  w.stick = {-1, 0};
  const float after = settle(a, w, {}, 12).x;
  CHECK(after < 2 && after > -1);
  w.stick = {0, 0};
  CHECK(std::abs(settle(a, w, {}, 30).x - after) < .01f);                  // nobody pushes, so nothing moves
  w.stick = {-1, 0};
  CHECK(glm::length(settle(a, w, {}, 120)) < 6.01f);
  const glm::vec2 last = settle(a, w, {}, 1);
  w.reach = 0, w.way = PadAim::Way::Free, w.held = false;
  CHECK(glm::distance(settle(a, w, {}, 2), last) < .01f);                  // the step after the button came up still means the same place
  // Pushed before the button: the usual way of aiming, until the thumb lets go. The spot doesn't come back with the stick.
  PadAim b;
  PadAim::Want u;
  u.stick = {1, 0};
  settle(b, u, {});
  u.way = PadAim::Way::Spot, u.held = true, u.reach = 6, u.id = 1;
  const float out = settle(b, u, {}).x;
  CHECK(out > 5.9f);
  u.stick = {0, 0};
  CHECK(std::abs(settle(b, u, {}).x - out) < .01f);
  // A leap goes all the way: where the fighter runs, or onto an opponent if it means to land on one.
  PadAim c;
  PadAim::Want l;
  l.move = {0, -1};
  settle(c, l, {}, 90);
  l.way = PadAim::Way::Leap, l.reach = 7, l.id = 2;
  CHECK(glm::distance(settle(c, l, {}, 1), glm::vec2(0, -7)) < .3f);
  PadAim d;
  settle(d, {}, {}, 90);
  CHECK(glm::distance(settle(d, l, foe, 1), foe[0].pos) < .01f);
  l.help = false;
  PadAim e;
  settle(e, {}, {}, 90);
  CHECK(glm::distance(settle(e, l, foe, 1), glm::vec2(0, -7)) < .3f);
  // A wall goes between the two, as far out as it can.
  PadAim f;
  PadAim::Want wall;
  settle(f, wall, {}, 90);
  wall.way = PadAim::Way::Wall, wall.held = wall.exact = true, wall.reach = 2.4f, wall.id = 3;
  CHECK(glm::distance(settle(f, wall, foe, 1), glm::normalize(foe[0].pos) * 2.4f) < .01f);
}
int action(const char* id) { for (size_t i = 0; i < Bindings::actions().size(); ++i) if (!std::strcmp(Bindings::actions()[i].id, id)) return int(i); return -1; }
void chosen() {
  constexpr int kRight = InputLayer::kMouse + GLFW_MOUSE_BUTTON_RIGHT;
  Bindings keys;
  InputLayer in;
  in.key(GLFW_KEY_Q, true);
  CHECK(keys.translate(in, false).keyDown(GLFW_KEY_Q));                       // as long as nothing is changed, nothing is touched
  keys.set(action("dash"), GLFW_KEY_Q);                                       // it was only a second key for the first skill, which keeps its own
  CHECK(keys.of(action("skill_1")) == GLFW_KEY_1 && keys.of(action("eyes_skill_1")) == GLFW_KEY_SPACE);
  InputLayer out = keys.translate(in, false);
  CHECK(out.keyPressed(GLFW_KEY_SPACE) && !out.keyDown(GLFW_KEY_Q) && !out.keyDown(GLFW_KEY_1));
  in = {}, in.key(GLFW_KEY_SPACE, true);
  CHECK(!keys.translate(in, false).keyDown(GLFW_KEY_SPACE) && keys.translate(in, true).keyDown(GLFW_KEY_Q));
  in = {}, in.key(GLFW_KEY_LEFT_SHIFT, true);
  CHECK(keys.translate(in, false).keyDown(GLFW_KEY_SPACE));                   // still does what it did
  CHECK(keys.shown("Space", false) == "Q" && keys.shown("1", false) == "1" && keys.shown("Q", true) == "Space" && keys.shown("Esc", true) == "Esc");
  // Two keys change places, also with the mouse, and a key of everybody meets those of both kinds of fighters.
  keys.reset(), keys.set(action("attack"), kRight);
  CHECK(keys.of(action("second")) == InputLayer::kMouse && keys.of(action("eyes_sights")) == InputLayer::kMouse);
  in = {}, in.button(GLFW_MOUSE_BUTTON_LEFT, true);
  out = keys.translate(in, true);
  CHECK(!out.buttonDown(GLFW_MOUSE_BUTTON_LEFT) && out.buttonPressed(GLFW_MOUSE_BUTTON_RIGHT));
  keys.set(action("attack"), InputLayer::kMouse);
  CHECK(keys.standard());
  keys.set(action("dash"), GLFW_KEY_ESCAPE);
  CHECK(keys.standard());
  // Whatever is chosen, no two actions of one fighter ever share a key, and it survives being saved.
  uint32_t dice = 7;
  const int count = int(Bindings::actions().size());
  for (int i = 0; i < 400; ++i) {
    dice = dice * 1664525u + 1013904223u;
    keys.set(int(dice >> 8) % count, i % 9 ? 'A' + int(dice >> 20) % 26 : InputLayer::kMouse + int(dice >> 20) % 5);
    for (const int kind : {Bindings::Usual, Bindings::Eyes}) {
      std::vector<int> all;
      for (int a = 0; a < count; ++a) if (Bindings::actions()[size_t(a)].who & (Bindings::Everybody | kind) && keys.of(a) != Bindings::kNone) all.push_back(keys.of(a));
      std::sort(all.begin(), all.end());
      CHECK(std::adjacent_find(all.begin(), all.end()) == all.end());
    }
  }
  Bindings again;
  again.take(keys.chosen());
  for (int a = 0; a < count; ++a) CHECK(again.of(a) == keys.of(a));
}
}
int main(int argc, char** argv) {
  const struct { const char* name; void (*run)(); } all[] = {{"presses", presses}, {"dead_zones", deadZones}, {"menus", menus}, {"devices", devices}, {"echoes", echoes}, {"choosing", choosing}, {"shared", shared}, {"aim", aim}, {"help", help}, {"spots", spots}, {"chosen", chosen}};
  for (const auto& t : all) if (argc < 2 || !std::strcmp(argv[1], t.name)) { std::printf("%s\n", t.name); t.run(); }
  if (failures) std::printf("%d failed\n", failures); else std::printf("all passed\n");
  return failures ? 1 : 0;
}
