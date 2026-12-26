// What a controller does to the input of the game: presses, dead zones, menus, changing between devices, and the aim of the right stick.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <GLFW/glfw3.h>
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
}
int main(int argc, char** argv) {
  const struct { const char* name; void (*run)(); } all[] = {{"presses", presses}, {"dead_zones", deadZones}, {"menus", menus}, {"devices", devices}, {"echoes", echoes}, {"choosing", choosing}, {"shared", shared}, {"aim", aim}, {"help", help}};
  for (const auto& t : all) if (argc < 2 || !std::strcmp(argv[1], t.name)) { std::printf("%s\n", t.name); t.run(); }
  if (failures) std::printf("%d failed\n", failures); else std::printf("all passed\n");
  return failures ? 1 : 0;
}
