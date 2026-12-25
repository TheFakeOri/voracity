#include "impl.h"
#include <algorithm>
#include <cmath>
#include "font_atlas.h"
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#include <stb_image.h>
#include <fstream>
#include <iterator>

namespace vor {
namespace {
constexpr float kLine = 1.22f;  // line height in units of the text size
struct Face {
  float kern[95][95]{};
  int atlasW = 1, atlasH = 1;
  Face() { for (const auto& k : font::kKerns) kern[k.a - 32][k.b - 32] = k.dx; }
};
Face& face() { static Face f; return f; }
int slot(char c) { return c >= 32 && c < 127 ? c - 32 : '?' - 32; }
float lineWidth(const std::string& s, size_t from, size_t to) {
  float x = 0;
  for (size_t i = from; i < to; ++i) x += font::kGlyphs[slot(s[i])].advance + (i + 1 < to ? face().kern[slot(s[i])][slot(s[i + 1])] : 0.f);
  return x / font::kEm;
}
template <class F> void lines(const std::string& s, F f) {
  for (size_t from = 0, n = 0;; ++n) {
    const size_t to = std::min(s.find('\n', from), s.size());
    f(from, to, n);
    if (to >= s.size()) break;
    from = to + 1;
  }
}
}  // namespace

bool Renderer::Impl::createFont() {
  int w = 0, h = 0, comp = 0;
  stbi_uc* px = stbi_load_from_memory(font::kAtlasPng, int(sizeof font::kAtlasPng), &w, &h, &comp, 1);
  if (!px) return false;
  const bool ok = uploadImage(px, uint32_t(w), uint32_t(h), VK_FORMAT_R8_UNORM, 1, false, font);
  stbi_image_free(px);
  face().atlasW = w;
  face().atlasH = h;
  return ok;
}

// All pictures share one image of kIconColumns x kIconRows cells. Each takes the first free block that is large enough.
int Renderer::Impl::addPicture(const std::string& rel, uint32_t wide, uint32_t high, std::string& error) {
  if (const auto it = pictureByPath.find(rel); it != pictureByPath.end()) return it->second;
  wide = std::clamp(wide, 1u, kIconColumns); high = std::clamp(high, 1u, kIconRows);
  cellTaken.resize(size_t(kIconColumns * kIconRows));
  uint32_t cx = 0, cy = 0;
  const auto eachCell = [&](auto f) { for (uint32_t y = cy; y < cy + high; ++y) for (uint32_t x = cx; x < cx + wide; ++x) f(size_t(y * kIconColumns + x)); };
  bool found = false;
  for (uint32_t i = 0; i < kIconColumns * kIconRows && !found; ++i) {
    cx = i % kIconColumns; cy = i / kIconColumns;
    if (cx + wide > kIconColumns || cy + high > kIconRows) continue;
    found = true;
    eachCell([&](size_t c) { found = found && !cellTaken[c]; });
  }
  if (!found) { error = "There is no room for the picture " + rel + "."; return -1; }
  int w = 0, h = 0, comp = 0;
  std::ifstream file(assetPath(rel), std::ios::binary);
  const std::vector<char> bytes{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
  stbi_uc* px = bytes.empty() ? nullptr : stbi_load_from_memory(reinterpret_cast<const stbi_uc*>(bytes.data()), int(bytes.size()), &w, &h, &comp, 4);
  if (!px) { error = "The picture " + rel + " could not be read."; return -1; }
  constexpr uint32_t kW = kIconColumns * kIconCell, kH = kIconRows * kIconCell;
  iconPixels.resize(size_t(kW) * kH * 4);
  const int dw = int(wide * kIconCell), dh = int(high * kIconCell);
  for (int y = 0; y < dh; ++y)
    for (int x = 0; x < dw; ++x) {
      // Average of the source pixels under this one. Colours are stored multiplied by their opacity, so edges stay clean when it is scaled.
      const int ax = x * w / dw, bx = std::max(ax + 1, (x + 1) * w / dw), ay = y * h / dh, by = std::max(ay + 1, (y + 1) * h / dh);
      float sum[4]{};
      for (int v = ay; v < by; ++v)
        for (int u = ax; u < bx; ++u) {
          const stbi_uc* s = px + (size_t(v) * size_t(w) + size_t(u)) * 4;
          for (int c = 0; c < 3; ++c) sum[c] += float(s[c]) * float(s[3]) / 255.f;
          sum[3] += float(s[3]);
        }
      uint8_t* out = &iconPixels[((size_t(cy) * kIconCell + size_t(y)) * kW + size_t(cx) * kIconCell + size_t(x)) * 4];
      for (int c = 0; c < 4; ++c) out[c] = uint8_t(sum[c] / float((bx - ax) * (by - ay)) + .5f);
    }
  stbi_image_free(px);
  eachCell([&](size_t c) { cellTaken[c] = true; });
  iconsChanged = true;
  const glm::vec2 cell(1.f / float(kIconColumns), 1.f / float(kIconRows));
  pictures.push_back(glm::vec4(cx, cy, cx + wide, cy + high) * glm::vec4(cell, cell));
  return pictureByPath[rel] = kFirstPicture + int(pictures.size()) - 1;
}
bool Renderer::Impl::uploadIcons() {
  iconsChanged = false;
  vkDeviceWaitIdle(gpu.device);
  gpu.destroyImage(icons);
  icons = {};
  return uploadImage(iconPixels.data(), kIconColumns * kIconCell, kIconRows * kIconCell, VK_FORMAT_R8G8B8A8_UNORM, 4, true, icons);
}

glm::vec2 Renderer::Impl::measure(const std::string& s, float size) {
  float w = 0, n = 0;
  lines(s, [&](size_t a, size_t b, size_t) { w = std::max(w, lineWidth(s, a, b)); ++n; });
  return {w * size, n * size * kLine};
}

void Renderer::Impl::addText(const UiText& t) {
  if (!(t.size > 0) || t.text.empty() || t.color.a <= 0) return;
  const float k = t.size / font::kEm, atlasW = float(face().atlasW), atlasH = float(face().atlasH);
  const float ascent = (kLine * font::kEm + font::kAscent + font::kDescent) * .5f;  // centres the capitals' line box
  lines(t.text, [&](size_t a, size_t b, size_t row) {
    const float start = std::round(t.pos.x - lineWidth(t.text, a, b) * t.size * (t.align == 1 ? .5f : t.align == 2 ? 1.f : 0.f));
    const float base = std::round(t.pos.y + (float(row) * kLine * font::kEm + ascent) * k);
    for (const float shadow : {1.f, 0.f}) {  // the soft backing of a whole line goes under all of its letters
      float x = start;
      for (size_t i = a; i < b; ++i) {
        const auto& g = font::kGlyphs[slot(t.text[i])];
        if (g.w) ui.push_back({{x + g.ox * k, base + g.oy * k, float(g.w) * k, float(g.h) * k}, t.color,
                               {float(g.x) / atlasW, float(g.y) / atlasH, float(g.x + g.w) / atlasW, float(g.y + g.h) / atlasH}, {k / font::kUnitsPerPixel, 0, shadow, 1}});
        x += (g.advance + (i + 1 < b ? face().kern[slot(t.text[i])][slot(t.text[i + 1])] : 0.f)) * k;
      }
    }
  });
}
}  // namespace vor
