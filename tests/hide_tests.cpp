// What may be left out of the picture because a wall stands in front of it.
#include <cstdio>
#include <glm/gtc/matrix_transform.hpp>
#include "hide.h"
using namespace vor;

static int failures = 0;
#define CHECK(x) do { if (!(x)) std::printf("  line %d: %s\n", __LINE__, #x), ++failures; } while (0)

// A box from lo to hi, its sides facing outwards.
static ModelData block(glm::vec3 lo, glm::vec3 hi, AlphaMode alpha = AlphaMode::Opaque) {
  ModelData m;
  for (int i = 0; i < 8; ++i) { Vertex v{}; v.pos = {i & 1 ? hi.x : lo.x, i & 2 ? hi.y : lo.y, i & 4 ? hi.z : lo.z}; m.vertices.push_back(v); }
  m.indices = {4, 5, 7, 4, 7, 6, 1, 0, 2, 1, 2, 3, 5, 1, 3, 5, 3, 7, 0, 4, 6, 0, 6, 2, 6, 7, 3, 6, 3, 2, 0, 1, 5, 0, 5, 4};
  Primitive p;
  p.indexCount = uint32_t(m.indices.size()), p.bounds.add(lo), p.bounds.add(hi);
  m.prims = {p}, m.materials.resize(1), m.materials[0].alpha = alpha;
  return m;
}
static Box box(glm::vec3 at, float half) { Box b; b.add(at - half), b.add(at + half); return b; }

int main() {
  const ModelData wall = block({-3, 0, -.3f}, {3, 2.5f, .3f});
  const std::vector<Solid> solids = solidsOf(wall);
  CHECK(solids.size() == 1 && solids[0].versions.size() == 1);
  CHECK(solidsOf(block({-3, 0, -.3f}, {3, 2.5f, .3f}, AlphaMode::Mask))[0].versions.empty());      // full of holes
  CHECK(solidsOf(block({-3, 0, -.3f}, {3, .4f, .3f}))[0].versions.empty());                         // too low to hide anything

  const auto look = [&](glm::vec3 eye, glm::vec3 to, const glm::mat4& world) {
    glm::mat4 proj = glm::perspective(.95f, 16 / 9.f, .05f, 170.f);
    proj[1][1] *= -1;
    const Box at = transformed(wall.prims[0].bounds, world);
    std::vector<Blinds::Piece> pieces{{&solids[0], &world, &at, 1}};
    Blinds b;
    b.open(proj * glm::lookAt(eye, to, glm::vec3(0, 1, 0)), eye, 2 * std::tan(.95f / 2));
    b.draw(pieces);
    return b;
  };
  const glm::mat4 plain(1), turned = glm::rotate(glm::mat4(1), 3.14159265f, glm::vec3(0, 1, 0)), mirrored = glm::scale(glm::mat4(1), glm::vec3(-1, 1, 1));
  for (const glm::mat4& world : {plain, turned}) {
    const Blinds b = look({0, 1.6f, 6}, {0, 1.6f, 0}, world);
    CHECK(b.hides(box({0, 1, -4}, .5f)));
    CHECK(b.hides(box({1.5f, .5f, -8}, .4f)));
    CHECK(!b.hides(box({0, 1, 3}, .5f)));                    // in front of it
    CHECK(!b.hides(box({0, 2.5f, -2}, .6f)));                // looks over it
    CHECK(!b.hides(box({6.2f, 1, -4}, .6f)));                // looks out at the side
    CHECK(!b.hides(box({0, 1, 6}, .5f)));                    // around the eye
    CHECK(!b.hides(transformed(wall.prims[0].bounds, world)));      // itself
  }
  CHECK(look({0, 1.6f, 6}, {0, 1.6f, 0}, mirrored).hides(box({0, 1, -4}, .5f)));
  Blinds none;
  CHECK(!none.hides(box({0, 1, -4}, .5f)));
  std::printf("%d failures\n", failures);
  return failures != 0;
}
