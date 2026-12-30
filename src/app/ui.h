#pragma once
#include <initializer_list>
#include <string>
#include <vector>
#include "input.h"
#include "render/renderer.h"
namespace vor {
// The look of everything drawn over the game: ink, bone and brass. Colours are what the screen shows.
namespace tone {
inline constexpr glm::vec4 kInk(.018f, .019f, .024f, 1), kCoal(.040f, .042f, .050f, 1), kSlate(.105f, .108f, .122f, 1), kBone(.925f, .895f, .835f, 1), kDim(.655f, .635f, .595f, 1),
  kFaint(.405f, .395f, .375f, 1), kBrass(.835f, .650f, .365f, 1), kGlow(1.f, .860f, .580f, 1), kGood(.615f, .765f, .520f, 1), kBad(.880f, .385f, .285f, 1), kShield(.74f, .84f, .92f, 1);
extern glm::vec4 kOwn, kFoe, kMate;              // the player, opponents and teammates: the player can choose others, see sides()
inline glm::vec4 with(glm::vec4 c, float a) { c.a *= a; return c; }
}
// Which colours tell the sides apart: 0 the usual ones, 1 and 2 for eyes that see red and green, or blue and yellow, alike.
void sides(int palette);
int sides();
glm::vec4 foeTone(int n);                       // where everybody is alone, each opponent has a colour of its own, counted from 0
glm::vec3 lightOf(glm::vec4 tone);              // the same colour for things in the world
void hudSize(float factor);                     // of uiScale, 1 = the usual
enum Face { kPlain = 0, kNarrow = 1, kTitle = 2, kLogo = 3 };
struct Box {
  glm::vec2 pos{0}, size{0};
  bool has(glm::vec2 p) const { return p.x >= pos.x && p.y >= pos.y && p.x < pos.x + size.x && p.y < pos.y + size.y; }
  glm::vec2 mid() const { return pos + size / 2.f; }
  float right() const { return pos.x + size.x; }
  float bottom() const { return pos.y + size.y; }
  Box grown(float by) const { return {pos - by, size + 2 * by}; }
};
struct Letters { float size = 18; glm::vec4 color{1}; int face = kPlain; float tracking = 0; int align = 0; float backing = 1, fall = 0; };   // align 0 left, 1 centre, 2 right

// The parts of a controller that prompts show: its buttons, then the sticks and the D-pad as a whole.
enum class Knob : int { A, B, X, Y, LB, RB, View, Menu, Guide, LeftPress, RightPress, Up, Right, Down, Left, LT, RT, LeftStick, RightStick, Cross, Sideways, Upright, None };
void prompts(bool controller, PadKind, const std::string& name = {});      // which device the player has in hand, and the controller that is connected; once per frame, before anything is drawn
bool controllerPrompts();
const std::string& controllerName();           // empty without a controller
std::string promptName(const std::string& key); // in letters: "RB" for "1" while a controller is in use

// Draws in units of its own: `k` pixels each, from `origin`. `alpha` goes over everything.
class Ui {
public:
  Ui(FrameScene& scene, glm::vec2 screen, float k) : s(scene), k(k), room(screen / k) {}
  FrameScene& s;
  float k, alpha = 1;
  glm::vec2 room, origin{0};                    // room: the screen in units

  void rect(Box, glm::vec4 color, float radius = 0);
  void shade(Box, glm::vec4 from, glm::vec4 to, glm::vec2 way, float radius = 0);                         // way: (1,0) = to the right
  void frame(Box, glm::vec4 color, float width = 1, float radius = 0);
  void soft(Box, glm::vec4 color, float blur, float radius = 0);                                          // for shadows and glows
  void leaning(Box, glm::vec4 color, float skew, glm::vec4 color2 = {}, glm::vec2 way = {0, 0});
  void line(glm::vec2 from, float length, glm::vec4 color, float thick = 1);                              // to the right, fades out at the end; a negative length goes left
  void rule(glm::vec2 centre, float length, glm::vec4 color, float thick = 1);                            // fades out at both ends
  void sign(Sign, glm::vec2 centre, float half, glm::vec4 color, float soft = 0);
  void picture(int icon, Box, glm::vec4 color = glm::vec4(1), float radius = 0, glm::vec4 part = {0, 0, 1, 1});  // also the shapes of abilities without a picture
  void wedge(Box, glm::vec4 color, float share, float radius = 0);                                        // clockwise
  float text(glm::vec2 pos, const std::string&, const Letters&);                                          // pos.y is the middle of the capitals; returns the width
  float paragraph(glm::vec2 pos, float width, const std::string&, const Letters&, float lines = 1.45f);   // pos.y is the middle of the first line; returns the height
  static std::vector<std::string> wrap(const std::string&, float width, const Letters&);
  static float width(const std::string&, const Letters&);
  static std::string fit(std::string, float width, const Letters&);                                       // shortens it with dots
  // A key cap, or a mouse for "LMB", "RMB" and "Wheel"; left.y is its middle; returns the width. The name is always the one on the keyboard: while the
  // player uses a controller, the button that does the same is drawn instead, see prompts().
  float key(glm::vec2 left, const std::string& name, float height, float strength = 1);
  static float keyWidth(const std::string& name, float height);
  float knob(glm::vec2 left, Knob, float height, float strength = 1);                                     // a part of a controller, in the same way
  static float knobWidth(Knob, float height);
  void layer() { s.layer(); }                   // what comes now covers everything before
private:
  void put(UiRect, Box);
};
std::string upper(std::string);
float menuScale(glm::vec2 screen);              // for screens laid out on 1600 x 900
float uiScale(glm::vec2 screen);                // for what lies over the fight, which grows a little slower than the window
float ease(float t);                            // 0..1, quick at first
float smooth(float t);

// What can be chosen on a screen, with the pointer, the arrow keys or WASD, and Enter or Space, or with a controller.
struct Choice { int id = 0; Box box; bool enabled = true; };                                              // box in pixels
class Focus {
public:
  struct Did { int pressed = -1; bool moved = false; int turned = 0; };                                   // turned: -1 or 1, left or right where nothing lies that way
  Did update(const InputLayer&, glm::vec2 pointer, const std::vector<Choice>&);
  void tick(float dt) { if (on != shown_) shown_ = on, lit = 0; lit = lit + dt / .16f > 1 ? 1 : lit + dt / .16f; }
  int on = -1;
  float lit = 0;                                // 0..1, how long the one that is on has been
private:
  int shown_ = -1;
};
Box pixels(const Ui&, Box units);
void button(Ui&, Box, const std::string&, bool on, bool enabled = true, float lit = 1, const std::string& note = {});   // the text in the middle, or on the left with a note on the right
void primary(Ui&, Box, const std::string& what, const std::string& note, bool on, float lit, float time);     // the one thing to press on a screen
void item(Ui&, Box, const std::string&, bool on, float lit);                                             // a line of a list of commands
void panel(Ui&, Box);                           // a dark sheet for text
void heading(Ui&, glm::vec2 pos, const std::string&, const std::string& over = {});                       // a title with a small line over it
void hints(Ui&, glm::vec2 right, const std::vector<std::pair<std::string, std::string>>&);                 // keys and what they do, ending at `right`. Leaves out what a controller in use has no button for
float hintsWidth(const std::vector<std::pair<std::string, std::string>>&);
}
