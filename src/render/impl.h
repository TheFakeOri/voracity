#pragma once
#include <atomic>
#include <map>
#include <memory>
#include <mutex>
#include <unordered_map>
#include "gpu.h"
#include "hide.h"
#include "renderer.h"
#include "workers.h"
namespace vor {
constexpr uint32_t kMaxLights = 32, kMaxOccluders = 64, kMaxSounds = 24, kMaxLamps = 8, kMaxTwists = 8, kMaxStills = 6, kBloomLevels = 6;
constexpr uint32_t kBentColumns = 16;        // a piece of the interface that is bent is drawn in so many columns, or it would only lean
constexpr VkFormat kHdr = VK_FORMAT_R16G16B16A16_SFLOAT, kLdr = VK_FORMAT_R8G8B8A8_UNORM, kDepth = VK_FORMAT_D32_SFLOAT, kAo = VK_FORMAT_R8_UNORM, kAoFar = VK_FORMAT_R32G32_SFLOAT, kGlow = VK_FORMAT_B10G11R11_UFLOAT_PACK32;

// These mirror shaders/common.glsl and the storage blocks in the effect shaders.
struct GpuLight { glm::vec4 posRadius, color; };
struct FrameData {
  glm::mat4 vp[2], view, proj, invViewProj, shadowMat;
  glm::vec4 eyeTime, sunDir, sunColor, fog, screen, params, envInfo, sh[9];
  GpuLight lights[kMaxLights];
  glm::vec4 sky, stage, vision;
  struct { glm::vec4 shape, more; } occluders[kMaxOccluders];
  glm::vec4 hearing;
  GpuLight sounds[kMaxSounds];
  glm::vec4 cover, air, window; glm::uvec4 sight; glm::vec4 detail;
  struct { glm::vec4 at, reach; glm::uvec4 walls; } lamps[kMaxLamps];
  glm::vec4 dark, lens, page, maw;
  glm::mat4 lastVp; glm::vec4 mirror, veil;
  glm::vec4 mind, mindAt, stills[kMaxStills], twists[kMaxTwists], bent;
};
struct InstanceRec { glm::vec4 rows[3]; glm::vec4 tint, flashDissolve, rimScale; glm::uvec4 misc, near; };
struct GpuParticle { glm::vec4 posSize, color, velStretch, uv; };
struct GpuDecal { glm::vec4 posDir, size, color, bounds, uv; glm::uvec4 shape; };
struct GpuEnergy { glm::vec4 posKind, shape, color, core, beyond, more; glm::mat4 through; };
struct TrailVertex { glm::vec4 posAcross, color, cut; };
struct UiItem { glm::vec4 rect, color, uv, p, color2{0}, q{0}; };
struct GpuMaterial { glm::vec4 base, emissive, mr; glm::uvec4 flags; struct { glm::vec4 m, o; } tex[5]; };
struct Push { glm::vec4 a{0}, b{0}; glm::uvec4 u{0}; };
static_assert(sizeof(InstanceRec) == 128 && sizeof(Push) == 48 && sizeof(GpuDecal) == 96);

struct GpuModel {
  ModelData data;                     // vertices, indices and pixels are dropped after the upload
  Buffer vertices, skin, indices, materials; VkDeviceSize looksAt = 0;       // vertices: see kPlace; looksAt: where the rest begins
  std::vector<Image> images; std::vector<VkDescriptorSet> sets;   // an image that other models use too is empty here
  Buffer staging; std::vector<VkDeviceSize> imageAt; VkDeviceSize materialStride = 0;   // between stageModel and finishModel
  std::vector<Solid> solids;          // what of it can hide other things, see Blinds
  bool dynamic = false;               // has a skin: treated as a character that stands on top of decals
};
struct DrawItem {
  uint64_t key = 0; float distance = 0; const GpuModel* model = nullptr; uint32_t prim = 0; uint32_t indices = 0, from = 0;     // indices: how many, from the one at `from`; both follow from the version that is drawn
  bool skinned = false, masked = false, blend = false, core = false, twoSided = false, flipped = false, dynamic = false, exact = false, plain = false;     // exact: never a simpler version; plain: nothing that Part::Arena leaves out
  InstanceRec rec;
};
struct Batch { const GpuModel* model; uint32_t prim, indices, from, first, count; bool skinned, masked, core, twoSided, flipped, dynamic, plain; };

// One part of the scenery, ready to be drawn, and the squares it is sorted into.
struct Prop { DrawItem item; Box box; float scale = 1, reach = 0; bool shadow = false, cutOut = false; uint32_t which = 0; glm::mat4 world{1}; };   // cutOut: masked even where nothing thins out; which: the place in the list it came with
struct Square { Box box; uint32_t first = 0, count = 0; };
enum SetSlot : uint32_t { BUniform, BInstances, BJoints, BShadow, BEnv, BBrdf, BAo, BDepth, BParticles, BDecals, BTrails, BUi, BFont, BIcons, BCover, BMoss, BMossNormal, BRipple, BGlass, BInset, BEnergies, BWalls, BBays, BRubble, BLast, BVeil, BNoise, BCount };

struct Frame {
  VkCommandPool pool = VK_NULL_HANDLE; VkCommandBuffer cmd = VK_NULL_HANDLE; VkFence done = VK_NULL_HANDLE; VkSemaphore acquired = VK_NULL_HANDLE;
  VkQueryPool clock = VK_NULL_HANDLE; bool timed = false, passing = false;
  VkDescriptorSet set = VK_NULL_HANDLE; Buffer uniform, instances, joints, particles, decals, trails, ui, energies;
};
struct Targets {
  glm::mat4 lastVp{1}; bool last = false;      // hdr holds the scene as it was lit for the last picture, seen through lastVp
  VkExtent2D size{}, window{}; Image ms, depthMs, hdr, depth, aoRaw, ao, air, ldr, veil; std::vector<Image> bloom;
  VkDescriptorSet resolveSet{}, depthSet{}, aoSet{}, airSet{}, compositeSet{}, presentSet{}; std::vector<VkDescriptorSet> downSets, upSets;
};
// What a quality level is made of.
struct Level { const char* name; int msaa; uint32_t shadowSize; float pixels, least; float shadowEffort, airSteps, aoDirections, aoSteps; int figures, things; float stray, speck, noShade; int looks; };   // pixels: at most this many millions in the scene, and at least `least` however slow it gets. No steps through the air or no directions: without mist or creases. stray: pixels a simpler shape may be off; speck: smaller than this many pixels isn't drawn; noShade: things smaller than this many metres cast no shadow; looks: along the way of a reflection, 0 = only the sky is reflected
enum Mark : uint32_t { MBegin, MShadow, MDepth, MOcclusion, MAir, MScene, MEffects, MBloom, MEnd, MCount };
struct Environment3d { Image cube; glm::vec4 sh[9]{}; };

struct Renderer::Impl {
  Gpu gpu; RendererConfig cfg; bool ready = false, needSwapchain = false, drawn = false;
  uint32_t width = 0, height = 0, frameIndex = 0;
  Quality quality = Quality::High; const Level& level() const; void setQuality(Quality); bool createShadowMaps(); void applyLevel();
  // Lowers the resolution of the scene when the graphics card needs too long for a frame.
  static constexpr uint32_t kVeil = 128;        // the squares of veil.frag along a side
  static constexpr float kShares[] = {1.f, .85f, .72f, .6f, .5f};
  float fixedShare = 0;                         // see Renderer::setScale
  VkFormat sceneFormat() const; VkFormat glowFormat() const; float probe(); float strength = -1, waited = 0;      // strength: see probe, -1 = not measured yet; waited: see Renderer::waited
  int share = 0, slow = 0, quick = 0, late = 0, patience = 240; float marks[MCount]{}, gpuMs = 0, buildMs = 0; void readClock(Frame&); void adapt(float ms);
  uint32_t drawn_ = 0, triangles = 0;                                       // of the last frame
  // The shadows of what never moves are kept, and only redrawn when the light's view moves on.
  bool passing = false;                         // Camera::passing of the frame being built
  Image stillShadow; glm::mat4 stillView{0}; uint64_t stillKey = 0; bool stillFresh = false, glassMoves = false; std::vector<VkRect2D> touched, moving;
  VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT; uint32_t shadowSize = 2048; std::atomic<VkDeviceSize> textureBytes{0}, geometryBytes{0};
  VkDescriptorSetLayout frameLayout{}, materialLayout{}, postSetLayout{}; VkPipelineLayout meshLayout{}, postLayout{};
  struct Pipes {
    // [skinned]
    VkPipeline shadow[2]{}, shadowMasked[2]{}, depth[2]{}, depthMasked[2]{}, solid[2]{}, equal[2]{}, figure[2]{}, figureEqual[2]{}, blend[2]{}, glass[2]{};      // solid and equal are for the arena; blend can draw anything
    VkPipeline sky{}, page{}, decal{}, ao{}, aoBlur{}, air{}, airBlend{}, resolve{}, depthResolve{}, bloomDown{}, bloomUp{}, composite{}, compositePlain{}, present{}, particle{}, trail{}, energy{}, ui{}, prefilter{}, probe{}, brdf{}, veil{};
    VkPipeline composites[2]{}, uiThere{};      // composite, compositePlain and ui once more, for drawing straight into the window
  } pipes;
  VkFormat presentFormat = VK_FORMAT_UNDEFINED;
  VkSampler linearClamp{}, linearRepeat{}, linearTile{}, nearest{}, shadowSampler{};
  Frame frames[kFrames]; Targets rt;
  // The inset: targets and buffers of its own, and no shadows from the sun. While it is put together, `rt` are its targets.
  static constexpr VkExtent2D kInsetSize{512, 288}; Frame insets[kFrames]; Targets insetTargets; bool insetThere = false, insetNow = false; bool drawInset(const FrameScene&, Frame& f, Frame& own);
  // What is seen through doorways is made the same way, but only as far as the lit scene, and with the shadows that the last picture left behind.
  struct View { Frame frames[kFrames]; Targets targets; bool there = false; glm::mat4 through{1}; } doors[kViews];
  static constexpr VkExtent2D kDoorSize{448, 448}; bool doorNow = false; bool drawDoor(const FrameScene&, Frame& f, View&);
  struct { glm::mat4 vp{1}, mat{1}; float texel = 0, on = 0; } lastShade;
  Image shadowMap, glassMap, brdfLut, font, icons, white, flatNormal, cover, moss, mossNormal, ripple, noise, walls, bays, rubble; Environment3d env;
  std::unordered_map<std::string, Image> shared;                            // textures that several models use, by name
  std::vector<std::unique_ptr<GpuModel>> models; std::unordered_map<std::string, ModelId> byPath;
  // Models on their way in, by path. `model` is empty afterwards if the file couldn't be used.
  struct Loading { enum { Waiting, Running, Done } state = Waiting; long order = 0; std::unique_ptr<GpuModel> model; std::string error; };
  mutable std::mutex loadLock; std::condition_variable loaded; std::map<std::string, std::shared_ptr<Loading>> loading; long orders = 0; TextureRules textureRules; std::map<std::string, bool> breakable;
  Workers workers;

  // Per-frame CPU data. Vectors keep their capacity between frames.
  FrameData fd{}; PoseScratch pose; mutable PoseScratch query; std::vector<DrawItem> solidItems, blendItems, shadowItems, stillItems, glassItems;
  std::vector<uint32_t> order; std::vector<Batch> solidBatches, blendBatches, shadowBatches, stillBatches, glassBatches;
  std::vector<InstanceRec> recs; std::vector<glm::vec4> joints; std::vector<GpuParticle> particles; std::vector<GpuDecal> decals;
  std::vector<TrailVertex> trailVerts; std::vector<GpuEnergy> energies; std::vector<int> energyViews; std::vector<glm::vec4> trailPoints; std::vector<UiItem> ui; std::vector<PointLight> lightList; std::vector<Occluder> occluderList;
  std::vector<glm::mat4> palette; float shadowRadius = 0;

  // pipelines.cpp
  bool createLayouts(); bool createPipelines(); bool createPresentPipeline(); void destroyPipelines(); void destroyPipelinesOnly();
  // environment.cpp
  bool createBrdf(); bool buildEnvironment(std::vector<glm::vec4> pixels, int w, int h); bool defaultEnvironment();
  // models.cpp
  bool loadCover(const std::string&, std::string& error); bool stageModel(GpuModel&); bool finishModel(GpuModel&); void destroyModel(GpuModel&);
  bool loadPage(const Page&, std::string& error); void patchPage(glm::ivec2 at, glm::ivec2 size, const std::vector<uint8_t>&);
  glm::vec4 page{0};                  // where its picture of the walls lies, see FrameData
  void readModel(const std::string& rel, Loading&); void readNext(); bool uploadTexture(const ImageData&, Image&);
  bool uploadImage(const void* px, uint32_t w, uint32_t h, VkFormat, uint32_t pixelBytes, bool mips, Image&);
  // scene.cpp
  void buildScene(const FrameScene&); void buildShadow(const FrameScene&); void addInstance(const Instance&, const glm::mat4& transform); void addBroken(const Instance&, const glm::mat4& transform); void addShade(const Box&);
  std::vector<Prop> props; std::vector<Square> squares; uint32_t sceneryNumber = 0; void setScenery(const std::vector<Instance>&); void addScenery(const FrameScene&);
  std::vector<glm::u8vec4> coarse; glm::ivec2 coarseSize{0};      // the picture of the ground once more, an eighth as large, see Renderer::coverAt
  struct Views { glm::vec4 camera[6], sun[4]; glm::vec3 eye; float perPixel = 0; } views;     // perPixel: metres a pixel covers at a distance of one
  Blinds blinds; std::vector<Blinds::Piece> pieces; std::vector<uint32_t> hiding; void drawBlinds(const FrameScene&); bool inTheWay(const Box&) const;      // hiding: the props that can hide others
  void put(DrawItem&, const Box&, float scale, bool inView, bool inSun, bool still);
  static bool describe(const GpuModel&, ModelId, const MeshNode&, const Instance&, const glm::mat4& world, DrawItem&);
  void nearOccluders(const Box&, glm::vec2 origin, bool small, uint32_t lights, glm::uvec4& out) const;
  bool nodeWorld(const Instance&, int node, PoseScratch&, glm::mat4& out) const;
  void buildEffects(const FrameScene&); void makeBatches(std::vector<DrawItem>&, bool byKey, std::vector<Batch>&);
  // text.cpp
  static constexpr uint32_t kIconCell = 128, kIconColumns = 16, kIconRows = 50;
  static constexpr int kFirstPicture = 64;   // ids below are the shapes ui.frag draws by itself
  std::vector<uint8_t> iconPixels; std::vector<glm::vec4> pictures; std::unordered_map<std::string, int> pictureByPath; std::vector<bool> cellTaken; bool iconsChanged = false;
  int addPicture(const std::string& rel, uint32_t wide, uint32_t high, std::string& error); bool uploadIcons();
  glm::vec4 pictureUv(int id) const { const size_t i = size_t(id - kFirstPicture); return id >= kFirstPicture && i < pictures.size() ? pictures[i] : glm::vec4(0); }
  bool createFont(); void addText(const UiText&); static glm::vec2 measure(const std::string&, float size, int face, float tracking);
  void addRect(const UiRect&);
  // renderer.cpp
  bool init(const RendererConfig&, std::string&); void destroy(); bool createTargets(VkExtent2D window, VkExtent2D scene); void destroyTargets();
  bool fit(Buffer&, VkDeviceSize, VkBufferUsageFlags); bool uploadFrame(Frame&); void writeFrameSet(Frame&); void destroyTargets(Targets&);
  void record(VkCommandBuffer, Frame&, uint32_t swapImage); void drawMeshes(VkCommandBuffer, const std::vector<Batch>&, int pass, int only);
  bool draw(const FrameScene&, std::string&, const FrameScene* inset, const std::vector<FrameScene>* views); bool screenshot(const std::string&);
  std::filesystem::path assetPath(const std::string&) const;
};
}
