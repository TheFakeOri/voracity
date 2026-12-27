#pragma once
#include <vector>
#include "gltf.h"
namespace vor {
// The bare shape of a part that is large enough to hide others, in its simpler versions, the finest first.
struct Solid { struct Version { std::vector<glm::vec3> corners; std::vector<uint32_t> indices; float shape = 0; }; std::vector<Version> versions; bool twoSided = false; };
std::vector<Solid> solidsOf(const ModelData&);   // one per primitive, without versions where it hides nothing worth mentioning

// A small picture of how far away the big still things are, drawn without the graphics card. Whatever lies behind it needs no drawing.
class Blinds {
public:
  struct Piece { const Solid* solid; const glm::mat4* world; const Box* box; float scale; };
  void open(const glm::mat4& viewProj, glm::vec3 eye, float perHeight);   // perHeight: metres the picture is high at a distance of one
  void draw(std::vector<Piece>& pieces);                                  // the ones that hide the most, as many as the time allows
  void close() { ready_ = false; }
  bool hides(const Box&) const;                                           // never true for something of which a pixel could be seen
  bool ready() const { return ready_; }
private:
  static constexpr int kWide = 256, kHigh = 144, kTile = 8;
  void raster(const Piece&, const Solid::Version&);
  glm::mat4 view_{1}; glm::vec3 eye_{0}; float perPixel_ = 0; bool ready_ = false;
  std::vector<float> near_, thin_, tiles_;       // one over the distance; 0 is open sky
  std::vector<glm::vec3> spots_;
};
}
