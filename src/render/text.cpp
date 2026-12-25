#include "impl.h"
#include <algorithm>
#include <cmath>
#include "font_atlas.h"
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#include <stb_image.h>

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
