#pragma once
// glTF loading and animation, free of any Vulkan.
#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include "renderer.h"
#include "texture.h"
namespace vor {
std::filesystem::path pathFromUtf8(const std::string&);
bool readFile(const std::filesystem::path&, std::vector<unsigned char>& out);

struct Vertex { glm::vec3 pos; int16_t normal[4]; int16_t tangent[4]; glm::vec2 uv0, uv1; uint8_t color[4]; };
static_assert(sizeof(Vertex) == 48);
constexpr size_t kPlace = sizeof(glm::vec3), kLooks = sizeof(Vertex) - kPlace;   // on the graphics card all places come first and the rest after them, because depth and shadows only need the places
struct SkinVertex { uint16_t joints[4]; uint16_t weights[4]; };
struct Box { glm::vec3 lo{1e30f}, hi{-1e30f}; void add(glm::vec3 p) { lo = glm::min(lo, p); hi = glm::max(hi, p); }
  void add(const Box& b) { lo = glm::min(lo, b.lo); hi = glm::max(hi, b.hi); } bool valid() const { return lo.x <= hi.x; } };
Box transformed(const Box&, const glm::mat4&);

struct ImageData {
  enum class Use : unsigned char { Any, Normal, Surface };   // Normal: only red and green are read; Surface: only green (roughness) and blue (metal)
  int width = 0, height = 0, levels = 1; bool srgb = false, translucent = false; Use use = Use::Any; Pixels format = Pixels::Rgba;
  std::vector<unsigned char> bytes;                          // all levels one after the other, the largest first
  std::string shared; std::shared_ptr<const ImageData> from; };   // a picture in a file of its own that several models use: its name, and its pixels until they are uploaded
struct SamplerDesc { int wrapS = 10497, wrapT = 10497, mag = 9729, min = 9987; bool operator==(const SamplerDesc&) const = default; };
struct TextureRef { int image = -1; SamplerDesc sampler; int uvSet = 0; glm::vec4 m{1, 0, 0, 1}; glm::vec2 offset{0}; };
enum class AlphaMode { Opaque, Mask, Blend };
struct MaterialData { glm::vec4 base{1}; glm::vec3 emissive{0}; float metallic = 1, roughness = 1, normalScale = 1, occlusion = 1, cutoff = .5f;
  AlphaMode alpha = AlphaMode::Opaque; bool doubleSided = false, unlit = false; int kind = 0; std::array<TextureRef, 5> tex; };
// MaterialData::kind, by the name of the material: 1 "water", 2 "glass", whose colour also shines.
struct Simpler { uint32_t firstIndex = 0, indexCount = 0; float error = 0, shape = 0; };   // shape: how far it strays from the real one, in mesh units; error: the same with a surcharge where the light falls differently
struct Primitive { uint32_t firstIndex = 0, indexCount = 0; int32_t vertexOffset = 0; int material = 0; bool skinned = false;
  Box bounds; std::vector<std::pair<int, Box>> jointBounds; float metresPerUnit = 1; std::vector<Simpler> simpler; };  // jointBounds: vertices each joint moves, in mesh space
struct Trs { glm::vec3 t{0}; glm::quat r{1, 0, 0, 0}; glm::vec3 s{1}; };
struct Node { std::string name; int parent = -1; Trs rest; glm::mat4 matrix{1}; bool useMatrix = false; };
struct Skin { std::vector<int> joints; std::vector<glm::mat4> inverseBind; };
struct MeshNode { int node = 0, skin = -1, prim = 0; };                               // one primitive drawn at one node
struct Channel { int node = 0; int path = 0; int interp = 0; std::vector<float> times; std::vector<glm::vec4> values; };  // path 0 t, 1 r, 2 s; interp 0 linear, 1 step, 2 cubic
struct Clip { std::string name; float start = 0, duration = 0; std::vector<Channel> channels; };

struct ModelData {
  std::vector<Vertex> vertices; std::vector<SkinVertex> skinVertices; std::vector<uint32_t> indices;  // skinVertices is empty or parallel to vertices
  std::vector<ImageData> images; std::vector<MaterialData> materials; std::vector<Primitive> prims;
  std::vector<Node> nodes; std::vector<Skin> skins; std::vector<MeshNode> meshNodes; std::vector<Clip> clips;  // parents come before children
  std::vector<MeshNode> shards;   // drawn instead of meshNodes once the model falls apart: each corner hangs on one of ModelInfo::chunks, see shatter.h
  std::vector<glm::mat4> restGlobals; ModelInfo info;
  Clip blink;                   // how the eyelids shut. It is called "Blink" in the file and is not among the clips; see Instance::blink
  std::vector<int> spine;       // joints from the waist to the chest that turn the upper body against the legs; may be empty
  std::vector<bool> upper;      // nodes that hang off the spine
};
// How textures are kept: the longest side for models with a skeleton and for all others, and whether the card reads compressed ones.
struct TextureRules { int figures = 2048, things = 2048; bool compress = false; };
using Each = std::function<void(size_t n, const std::function<void(size_t)>&)>;   // runs a function for 0 .. n - 1, perhaps on several threads
bool loadImageFile(const std::filesystem::path&, bool srgb, ImageData&);   // PNG or JPEG
void sharedUploaded(const std::string& name);   // from now on nobody needs its pixels ...
void forgetShared();                             // ... until this
bool loadGltf(const std::filesystem::path&, const TextureRules&, const Each&, ModelData&, std::string& error);

struct PoseScratch { std::vector<Trs> a, b; std::vector<uint8_t> masked; std::vector<glm::mat4> globals, turned; std::vector<glm::vec3> goals; };
// The part of a pose that sets the legs apart from the upper body.
struct LowerBody { int clip = -1; float time = 0, weight = 0, twist = 0; };   // twist: radians the upper body turns about the vertical axis
// Fills scratch.globals with model-space node matrices. Clip -1 is the bind pose.
void evaluatePose(const ModelData&, int clipA, float timeA, int clipB, float timeB, float blend, PoseScratch&, const LowerBody& legs = {}, const ClipLayer& old = {});   // old: mixed into A by its weight
void evaluateLayers(const ModelData&, const std::vector<ClipLayer>&, const std::vector<NodeTurn>&, PoseScratch&);
bool poseInstance(const ModelData&, const Instance&, PoseScratch&);  // false when the instance shows the bind pose, see ModelData::restGlobals
}
