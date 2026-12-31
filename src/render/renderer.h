#pragma once
#include <cstdint>
#include <map>
#include <optional>
#include <memory>
#include <string>
#include <vector>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
struct GLFWwindow;
namespace vor {
using ModelId = int32_t;                       // -1 is invalid
struct ClipInfo { std::string name; float duration = 0; };
struct Chunk { glm::vec3 centre{0}, half{0}; float volume = 0; };       // a piece of a model that can fall apart: the box around it, in the space of the model
struct ModelInfo { glm::vec3 boundsMin{0}, boundsMax{0}; std::vector<ClipInfo> clips; std::vector<Chunk> chunks; };      // chunks: see Renderer::setBreakable

struct Camera { glm::vec3 eye{0,16,9}, target{0}; float fovY = 0.6f, nearZ = 0.5f, farZ = 120.f;
  bool passing = false; };       // a short look from far away, which says nothing about what the graphics card can keep up with
// One more clip on top of the pose below it. `mask` is a node whose subtree the clip moves, -1 = the whole model.
struct ClipLayer { int clip = -1; float time = 0, weight = 1; int mask = -1; };
struct NodeTurn { int node = -1; float yaw = 0; };  // turns a node and what hangs on it around the model's up axis, after the clips
// What a body does that no clip knows about, made after the clips, in the space of the model (x to its left, y up, z ahead) and in this order.
struct Bend { int node = -1; glm::quat turn{1, 0, 0, 0}; };        // turns a node and what hangs on it about where the node is
// A hand or a foot goes to a place, and the two bones above it follow.
struct Reach { int upper = -1, lower = -1, end = -1;
  glm::vec3 to{0};                             // metres. With `from` a place beside that node, which turns with it. Without: how far from where the clips have it, whatever the hips do
  int from = -1; float weight = 1;
  glm::vec3 elbow{0};                          // the side on which the joint in between goes out, seen as `to` is; 0 = where it is
  float turn = 0;                              // without `from`: radians it turns about the upright line. It keeps its slant
  float keep = 0; };                           // with `from`: 0..1, how far the hand, and what is in it, keeps its slant too
struct Instance {
  ModelId model = -1; glm::mat4 transform{1};
  int clipA = -1, clipB = -1;                  // indexes into ModelInfo::clips; -1 is bind pose
  float timeA = 0, timeB = 0, blend = 0;       // blend 0 = all A, 1 = all B; times in seconds, caller wraps
  int clipOld = -1; float timeOld = 0, old = 0;      // a clip that A has not quite replaced yet, for a move cut off by the next one: its share of the pose below B
  int clipLegs = -1; float timeLegs = 0, legs = 0;   // a clip for the legs alone, mixed in by `legs`
  float twist = 0;                             // radians the upper body turns against the legs
  float blink = 0;                             // 0 eyes open .. 1 shut, for models that have eyelids
  glm::vec4 tint{1};                           // multiplies base colour
  uint32_t dye = 0;                            // another colour for clothes and metal, of characters only, from dyeOf(); 0 = as they are
  glm::vec3 flash{0};                          // added emissive (hit flash)
  glm::vec3 rim{0};                            // team-colour rim light, 0 = none
  float dissolve = 0;                          // 0 solid .. 1 gone, noisy glowing edge
  float glow = 1;                              // multiplies the light the materials give off by themselves
  bool castShadow = true;
  bool still = false;                          // never moves or changes: its shadow is drawn once and kept
  bool shadowOnly = false;                     // only its shadow is there
  bool inHand = false;                         // held up to the camera: in front of everything, so that it never sinks into a wall
  bool throughWalls = false;                   // only an outline in the colour of `rim`, which nothing covers but what is `inHand`
  bool fromAbove = false;                      // in the flat view, see FrameScene::page: shown from above, where others are seen from the front
  bool seeThrough = false;                     // thins out where it stands between the camera and the vision's eye
  float reach = 0;                             // metres from the camera after which it is not drawn any more; 0 = however far
  std::vector<ClipLayer> layers;               // if not empty, these make the pose, bottom first, and clipA and clipB are ignored
  std::vector<NodeTurn> turns;                 // only together with layers
  int hips = -1; glm::vec3 shift{0};           // this node, with all that hangs on it, is moved by so much before the bends
  std::vector<Bend> bends; std::vector<Reach> reaches;      // nobody has these without a skeleton
  std::vector<int> hidden;                     // nodes whose meshes are not drawn
  std::vector<glm::mat4> bones;                // where the joints of its skin are, in their order and relative to `transform`, instead of any clip.
                                               // Of a model that can fall apart: how each of its chunks has moved since it was whole
  int parent = -1, parentNode = -1;            // rides on this node of an earlier instance in the scene; `transform` is then relative to the node
};
uint32_t dyeOf(glm::vec3 color);               // linear, 0..1; black is no dye
struct PointLight { glm::vec3 pos{0}; float radius = 5; glm::vec3 color{1}; };  // HDR colour
// An additive HDR soft billboard. With a picture it covers what is behind it instead, turned by `angle`.
struct Particle { glm::vec3 pos{0}; float size = .1f; glm::vec4 color{1}; float stretch = 0; glm::vec3 vel{0}; int picture = -1; float angle = 0; };   // picture: from loadPicture, or kFlame
inline constexpr int kFlame = -2;           // a burning flame that stands on `pos`, `size` is half its width and `angle` makes it differ from others
enum class DecalShape : uint32_t { Disc, Ring, Cone, Line, Arrow, Picture, Beam, Arc, Eye };
struct Decal {                                 // projected on the ground plane y~0
  DecalShape shape = DecalShape::Ring; glm::vec2 pos{0}; float angle = 0;
  glm::vec2 size{1};                           // Disc/Ring: radius,x thickness,y. Arc: the same, but only `fill` of the circle, with `angle` in its middle and thin ends. Cone: radius, half-angle. Line/Arrow: length, width. Picture: half its side. Eye: half its width, and how far (as a share of that) its iris is turned towards `angle`, below 0: not a fly's but a human one; `fill` is how far it is open
  glm::vec4 color{1}; float fill = 1;          // 0..1 progress sweep
  int picture = -1;                            // from loadPicture, for DecalShape::Picture
};
// xyz + half width: a ribbon of light that turns its face to the eye (dash streaks). With `cut` it is the sweep of a blade instead: it lies flat around
// `centre`, bright along its outer edge, with a body of `tint` that covers what is behind it and falls to strips as `worn` goes from 0 to 1.
struct Trail { std::vector<glm::vec4> points; glm::vec4 color{1}; bool cut = false; glm::vec3 centre{0}, tint{1}; float worn = 0, cover = 0, seed = 0; };
// Shapes that UiRect::icon can draw without a picture.
inline constexpr int kInset = 63;             // for UiRect::icon: the picture of the inset, see Renderer::draw
enum class Sign : int { Slash, Bolt, Chevrons, Skull, Fang, Left, Right, Check, MouseLeft, MouseRight, MouseWheel, Die, Cross, Drop, FangRight, FangLeft, Disc, Count };
struct UiRect { glm::vec2 pos, size; glm::vec4 color; float radius = 0; float radial = -1; int icon = -1; glm::vec4 part{0,0,1,1};  // icon: a Sign, or from loadPicture, of which `part` (left, top, right, bottom) is shown. Pixels, top-left origin; radial>=0 = clockwise cooldown wedge 0..1
  glm::vec4 color2{0}; glm::vec2 fade{0};      // fade: the way from color to color2 across the rectangle, (1,0) = to the right, (0,1) = down; 0 = color everywhere
  float skew = 0, border = 0, soft = 0; };     // pixels. skew: the top edge stands this far to the right of the bottom one. border: only an edge this wide, inside. soft: blurred by this much, for shadows and glows
// face: 0 text, 1 narrow, for labels and numbers, 2 for titles, 3 the letters of VORACITY for the wordmark, and no others.
struct UiText { glm::vec2 pos; float size = 18; glm::vec4 color{1}; std::string text; int align = 0;   // align 0 left, 1 centre, 2 right; ASCII
  int face = 0; float tracking = 0;            // tracking: extra space between letters, as a share of the size
  float backing = 1; float fall = 0; };        // backing: strength of the soft dark edge, for text on top of the scene. fall: how much darker the foot of the letters is
// Light that is more than a spot: a doorway with another place behind it, a heap of glowing vapour, or a boiling ball. energy.frag draws them.
struct Energy { enum Kind { Doorway, Vapour, Orb, Window, Dome } kind = Doorway;
  glm::vec3 pos{0}; glm::vec2 half{1};         // Doorway: stands on `pos`. Vapour: radius and height of the heap around `pos`. Orb: radius in x. Window: as a Doorway, but with a frame like the face of a clock. Dome: radius and height of a clear shell around `pos`
  float angle = 0, amount = 1, seed = 0;       // angle: the way a doorway faces; amount: 0 closed or thin .. 1
  glm::vec4 color{1}; glm::vec3 core{1};       // core: of what is hottest in it
  float special = 0;                           // Doorway: how clear the view is, 0 = only a whirl. Orb: 1 = wild. Window, Dome: the share of its time that is left
  int view = -1; glm::vec3 beyond{0}; float wide = 1; int id = -1; };   // Doorway: which of draw()'s views is seen in it, how far away the other end stands, how much more than the true piece is shown; id is the caller's
struct Twist { glm::vec3 pos{0}; float radius = 1, turn = 0; };     // the picture is wound up around `pos`, by up to `turn` radians, but not in the very middle
struct Environment {
  glm::vec3 sunDir{-.45f,-1.f,-.35f}, sunColor{3.2f,2.9f,2.5f};
  float iblIntensity = 1.f, exposure = 1.f, fogDensity = .008f; glm::vec3 fogColor{.05f,.06f,.09f};
  float vignette = .25f; float hurt = 0;       // hurt: red screen edge pulse 0..1
  float slow = 0;                              // 0..1: time goes by more slowly than it should. Colours fade, and towards the edge the picture falls into the facets of an insect's eye
  std::optional<glm::vec3> present;            // while `past` shows: around here everything keeps its colours
  float past = 0;                              // 0..1: another time spreads from the middle of the picture, like an old photograph. Not together with `slow`
  // 0..1: how mad whoever looks has become. Nothing keeps its shape, first at the edge; from about .4 everything is there twice, from .6 the edge folds up and eyes open in it.
  // trance: the picture falls into itself around `madBy`, who alone stays as he is. jolt: a blow against the mind that fades. steady: with little movement.
  float mad = 0, trance = 0, jolt = 0; bool steady = false; std::optional<glm::vec3> madBy;
  std::vector<Twist> twists;                   // the first 8 count
  std::vector<glm::vec4> stills;               // around these, xyz and how far, the picture keeps its shape and its colours; the first 6 count, and no twist reaches into them
  float bent = 0, wrench = 0;                  // 0..1: how far everything that lies over the picture is out of shape, its letters too, and a jerk that goes through it
  glm::vec3 skyTint{1};                        // multiplies the image-based light
  float canopy = 0;                            // 0..1 drifting leaf and cloud shade in the sunlight
  float lake = -1e3f;                          // height of the water around the play area
  float mist = 0, shafts = 0;                  // ground mist where the cover picture has it, and sunlight seen in the air
  bool cover = false; glm::vec2 coverHalf{1};  // lay the picture from loadCover over the ground, which reaches this far around the origin
  glm::vec2 stage{0};                          // half size of the play area around the origin; the ground outside gets darker. 0 = off
};
// An upright pillar or box that throws shadows from point lights and, if it blocks sight, hides ground in the fog of war.
struct Occluder { glm::vec2 center{0}, half{.5f}; float angle = 0, height = 2; bool circle = true, sight = false; };
// The arena as a flat page. walls: four bytes for every place, row by row from north to south: how far it is to the nearest tall and to the nearest low wall,
// 0 = `reach` metres inside, 255 = as far outside. bays: a picture of what stands behind the open space, rubble: one of what the walls are made of.
struct Page { std::vector<uint8_t> walls; int width = 0, height = 0; glm::vec2 half{1}; float reach = 2; std::string bays, rubble; };
// Light that falls on the ground in one direction. It matters in the dark, and with `beyond` it lifts the fog of war.
struct Lamp { glm::vec2 pos{0}; float angle = 0, length = 5, halfAngle = .5f, strength = 1, glow = 0; bool beyond = false; };   // glow: how much warmer and brighter it makes what it falls on
struct Vision { glm::vec2 eye{0}; float strength = 0;     // fog of war seen from `eye`; strength 0 = off
  float dark = 0, near = 0; std::vector<Lamp> lamps; };   // dark: 1 = nothing is seen but what is this near to the eye or in the light of the first 8 lamps
struct Lens { float strength = 0, light = 0, disturbed = 0; };   // the look of a picture from a camera; light: its own is on
// Seeing by ear: the picture goes dark except for faint outlines of what stands around, and a rough smudge where each sound was made.
struct Sound { glm::vec3 pos{0}; float size = 1; glm::vec3 color{1}; float seed = 0; };
struct Hearing { float strength = 0, pulse = 1e3f; std::vector<Sound> sounds; };   // pulse: seconds since an echo went out from the vision's eye
// The edge of the round area that is still safe: a burning line with a curtain over it, and everything behind it is eaten away.
struct Maw { glm::vec2 pos{0}; float radius = 0, amount = 0; };     // amount: 0 = there is none
struct FrameScene {
  Camera camera; Environment env; float time = 0;
  std::vector<Instance> instances; std::vector<PointLight> lights; std::vector<Particle> particles;
  bool scenery = false, sceneryThins = true;       // show what setScenery was given; thins: as Instance::seeThrough says
  std::vector<uint32_t> gone;                      // the places in that list, in order, of what isn't to be shown, because it fell apart
  std::vector<Decal> decals; std::vector<Trail> trails; std::vector<Energy> energies; std::vector<UiRect> rects; std::vector<UiText> texts;
  struct UiLayer { size_t rects, texts; };
  std::vector<UiLayer> layers;                     // see layer()
  void layer() { layers.push_back({rects.size(), texts.size()}); }   // texts cover rectangles; whatever comes after this call covers both
  bool page = false;                               // seen as a flat page (Renderer::loadPage), straight from above: the walls are cut open and there is a ruin behind them
  std::vector<Occluder> occluders; Vision vision;  // the 64 occluders nearest to the camera's target count
  Lens lens; Maw maw; Hearing hearing;                                 // the first 24 sounds count
};
// Medium looks nearly the same as High at a fraction of the cost; Low gives up some smoothness and depth for slow graphics cards.
enum class Quality { Low, Medium, High };
struct RendererConfig { GLFWwindow* window = nullptr; int width = 1600, height = 900; // window null = offscreen
  bool vsync = true, validation = false; int msaa = 4; int shadowSize = 4096; std::string assetDir;   // msaa and shadowSize: no more than this, whatever the quality
  Quality quality = Quality::High; bool adaptive = false, pictures = true; };    // pictures: screenshot() may be called; without it the finished picture goes straight to the window, which saves a copy of it. adaptive: draws the scene, not the interface, at a lower resolution while the graphics card can't keep up
class Renderer {
public:
  Renderer(); ~Renderer();
  bool init(const RendererConfig&, std::string& error);   // error is a sentence the player can act on
  ModelId loadModel(const std::string& relPath, std::string& error); // relative to assetDir; repeated loads are shared
  // A .png for UiRect::icon, decals and particles, scaled to fit cells of 128 pixels. Repeated loads are shared; -1 if it can't be used.
  int loadPicture(const std::string& relPng, std::string& error, int cellsWide = 1, int cellsHigh = 1);
  // Reads models in the background on several threads, in this order, so that loadModel only has to hand them to the graphics card.
  // `first` puts them before everything asked for until now, also those that were asked for already.
  void fetch(const std::vector<std::string>& relPaths, bool first = false);
  bool fetched(const std::string& relPath) const;  // loadModel won't have to wait: it is loaded, read, or was never asked for
  // One picture for the whole ground: red moss, green water, blue mist, alpha how open the sky is there. Optional.
  bool loadCover(const std::string& relPng, std::string& error);
  glm::vec4 coverAt(glm::vec2 pos, glm::vec2 half) const;        // roughly what that picture says about a place of the ground, 0..1. half: Environment::coverHalf
  bool loadPage(const Page&, std::string& error);       // for FrameScene::page
  void patchPage(glm::ivec2 at, glm::ivec2 size, const std::vector<uint8_t>& walls);      // replaces a piece of Page::walls
  bool loadEnvironment(const std::string& relHdr, std::string& error); // equirect .hdr; optional, has a built-in sky fallback
  // Everything that stands around for good, handed over once instead of in every scene. It is sorted into squares, so what is out of view costs nothing.
  // Animation, dissolving, parents and the like are ignored. Replaces what was there before; call it when the models are loaded.
  void setScenery(const std::vector<Instance>&);
  // Models that can fall apart, by their names, and whether what they are made of is brittle, so that large blocks of it break as well. Only counts for what is loaded later.
  void setBreakable(const std::map<std::string, bool>& relPaths);
  const ModelInfo& info(ModelId) const;
  int node(ModelId, const std::string& name) const;       // -1 when the model has no node of that name
  struct NodeInfo { std::string name; int parent = -1; glm::vec3 at{0}; };       // at: where it is as long as no clip moves it
  std::vector<NodeInfo> nodes(ModelId) const;             // parents come before children
  bool nodeTransform(const Instance&, int node, glm::mat4& world) const; // where a node of a posed instance is; ignores Instance::parent
  void resize(int w, int h);                              // framebuffer pixels; 0x0 = minimised, draw() then does nothing
  // The inset is a second, small picture that the interface can show as kInset. It is kept until the next one, so it needs no redrawing every frame.
  // `views` are what the doorways of the scene look out on, at most kViews of them, each from a camera made by lookThrough. They are drawn anew every time.
  static constexpr int kViews = 4;
  bool draw(const FrameScene&, std::string& error, const FrameScene* inset = nullptr, const std::vector<FrameScene>* views = nullptr);
  static Camera lookThrough(const Camera&, const Energy& doorway);
  bool screenshot(const std::string& pngPath);            // last drawn frame
  static glm::vec2 textSize(const std::string&, float size, int face = 0, float tracking = 0);
  void setQuality(Quality);                               // between frames; textures loaded from then on follow it, those that are there stay
  Quality quality() const;
  void setVsync(bool);                                    // between frames
  void setScale(float share);                             // of the window's width and height the scene is drawn in, whatever the quality; 0 = as the quality says, and less while the card can't keep up
  Quality suggested();                                    // what this graphics card should start with; measures it the first time, which takes a tenth of a second
  bool struggling() const;                                // for seconds now it has been too slow even at the lowest resolution of this quality
  float cardTime() const, waited() const;                 // milliseconds: what the graphics card needs for a picture, 0 = unknown, and how much of the last draw() was only waiting for it or for the screen
  std::string report() const;                             // a few lines on the last frame: resolution, time per part of the picture, triangles, memory
  std::string deviceName() const; int validationErrors() const;
private: struct Impl; std::unique_ptr<Impl> p;
};
}
