#include "texture.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include "gltf.h"

namespace vor {
namespace {
const std::array<float, 256>& toLinear() {
  static const auto t = [] { std::array<float, 256> v{}; for (int i = 0; i < 256; ++i) { const float c = float(i) / 255; v[size_t(i)] = c <= .04045f ? c / 12.92f : std::pow((c + .055f) / 1.055f, 2.4f); } return v; }();
  return t;
}
const std::array<unsigned char, 8192>& toSrgb() {
  static const auto t = [] { std::array<unsigned char, 8192> v{}; for (size_t i = 0; i < v.size(); ++i) { const float l = float(i) / float(v.size() - 1); v[i] = (unsigned char)std::lround(255 * (l <= .0031308f ? l * 12.92f : 1.055f * std::pow(l, 1 / 2.4f) - .055f)); } return v; }();
  return t;
}

struct Bits {
  uint64_t lo = 0, hi = 0; int at = 0;
  void put(uint64_t v, int n) { if (at < 64) { lo |= v << at; if (at + n > 64) hi |= v >> (64 - at); } else hi |= v << (at - 64); at += n; }
};
constexpr int kWeights[16] = {0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64};

// BC7 mode 6: one line through the colours of the block with 16 steps on it.
void bc7(const unsigned char px[64], unsigned char out[16]) {
  float v[4][16], mean[4], lo[4], hi[4];
  for (int c = 0; c < 4; ++c) {
    float sum = 0; lo[c] = 255; hi[c] = 0;
    for (int i = 0; i < 16; ++i) v[c][i] = px[i * 4 + c];
    for (int i = 0; i < 16; ++i) sum += v[c][i], lo[c] = std::min(lo[c], v[c][i]), hi[c] = std::max(hi[c], v[c][i]);
    mean[c] = sum / 16;
  }
  const bool opaque = lo[3] == 255;
  float dir[4] = {hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2], hi[3] - lo[3]};
  if (dir[0] + dir[1] + dir[2] + dir[3] > 0) {
    float cov[4][4];
    for (int a = 0; a < 4; ++a) for (int b = a; b < 4; ++b) {
      float s = 0;
      for (int i = 0; i < 16; ++i) s += (v[a][i] - mean[a]) * (v[b][i] - mean[b]);
      cov[a][b] = cov[b][a] = s;
    }
    int widest = 0;
    for (int c = 1; c < 4; ++c) if (cov[c][c] > cov[widest][widest]) widest = c;
    for (int c = 0; c < 4; ++c) if (cov[widest][c] < 0) dir[c] = -dir[c];
    for (int pass = 0; pass < 3; ++pass) {
      float n[4], big = 0;
      for (int a = 0; a < 4; ++a) { n[a] = cov[a][0] * dir[0] + cov[a][1] * dir[1] + cov[a][2] * dir[2] + cov[a][3] * dir[3]; big = std::max(big, std::fabs(n[a])); }
      if (big <= 0) break;
      for (int a = 0; a < 4; ++a) dir[a] = n[a] / big;
    }
  }
  const float len2 = dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2] + dir[3] * dir[3];
  float t0 = 0, t1 = 0;
  if (len2 > 0) {
    float t[16];
    for (int i = 0; i < 16; ++i) t[i] = ((v[0][i] - mean[0]) * dir[0] + (v[1][i] - mean[1]) * dir[1] + (v[2][i] - mean[2]) * dir[2] + (v[3][i] - mean[3]) * dir[3]) / len2;
    t0 = t1 = t[0];
    for (int i = 1; i < 16; ++i) t0 = std::min(t0, t[i]), t1 = std::max(t1, t[i]);
  }
  float want[2][4];
  for (int c = 0; c < 4; ++c) want[0][c] = std::clamp(mean[c] + dir[c] * t0, 0.f, 255.f), want[1][c] = std::clamp(mean[c] + dir[c] * t1, 0.f, 255.f);

  int q[2][4], p[2], index[16];
  const auto settle = [&] {          // ends in the steps the format knows, and the nearest place on the line for every pixel
    float end[2][4];
    for (int e = 0; e < 2; ++e) {
      float best = 1e30f;
      for (int bit = opaque ? 1 : 0; bit < 2; ++bit) {
        int k[4]; float off = 0;
        for (int c = 0; c < 4; ++c) { k[c] = std::clamp(int((want[e][c] - float(bit)) * .5f + .5f), 0, 127); const float d = float(k[c] * 2 + bit) - want[e][c]; off += d * d; }
        if (off < best) { best = off; p[e] = bit; for (int c = 0; c < 4; ++c) q[e][c] = k[c]; }
      }
      for (int c = 0; c < 4; ++c) end[e][c] = float(q[e][c] * 2 + p[e]);
    }
    float d[4], l2 = 0;
    for (int c = 0; c < 4; ++c) d[c] = end[1][c] - end[0][c], l2 += d[c] * d[c];
    const float scale = l2 > 0 ? 15 / l2 : 0;
    for (int i = 0; i < 16; ++i) {
      const float t = ((v[0][i] - end[0][0]) * d[0] + (v[1][i] - end[0][1]) * d[1] + (v[2][i] - end[0][2]) * d[2] + (v[3][i] - end[0][3]) * d[3]) * scale;
      index[i] = int(std::min(std::max(t, 0.f), 15.f) + .5f);
    }
  };
  settle();
  if (len2 > 0) {                    // with the steps known, the best ends follow from least squares
    float aa = 0, ab = 0, bb = 0, x[4]{}, y[4]{};
    for (int i = 0; i < 16; ++i) {
      const float b = float(kWeights[index[i]]) / 64, a = 1 - b;
      aa += a * a; ab += a * b; bb += b * b;
      for (int c = 0; c < 4; ++c) x[c] += a * v[c][i], y[c] += b * v[c][i];
    }
    if (const float det = aa * bb - ab * ab; det > 1e-3f) {
      for (int c = 0; c < 4; ++c) want[0][c] = std::clamp((x[c] * bb - y[c] * ab) / det, 0.f, 255.f), want[1][c] = std::clamp((y[c] * aa - x[c] * ab) / det, 0.f, 255.f);
      settle();
    }
  }
  const int first = index[0] >= 8;   // the top bit of the first pixel is not stored and has to be 0
  if (first) for (int& i : index) i = 15 - i;
  Bits b;
  b.put(64, 7);
  for (int c = 0; c < 4; ++c) b.put(uint64_t(q[first][c]), 7), b.put(uint64_t(q[1 - first][c]), 7);
  b.put(uint64_t(p[first]), 1); b.put(uint64_t(p[1 - first]), 1);
  b.put(uint64_t(index[0]), 3);
  for (int i = 1; i < 16; ++i) b.put(uint64_t(index[i]), 4);
  std::memcpy(out, &b.lo, 8); std::memcpy(out + 8, &b.hi, 8);
}

// One channel, 8 steps between its smallest and its largest value.
void bc4(const unsigned char px[64], int channel, unsigned char out[8]) {
  int lo = 255, hi = 0;
  for (int i = 0; i < 16; ++i) lo = std::min<int>(lo, px[i * 4 + channel]), hi = std::max<int>(hi, px[i * 4 + channel]);
  uint64_t bits = uint64_t(hi) | uint64_t(lo) << 8;
  if (hi > lo) for (int i = 0; i < 16; ++i) {
    const int s = ((hi - px[i * 4 + channel]) * 14 + (hi - lo)) / (2 * (hi - lo));    // 0 at hi .. 7 at lo
    bits |= uint64_t(s == 0 ? 0 : s == 7 ? 1 : s + 1) << (16 + 3 * i);
  }
  std::memcpy(out, &bits, 8);
}
}  // namespace

size_t levelBytes(Pixels f, int w, int h) { return f == Pixels::Rgba ? size_t(w) * size_t(h) * 4 : size_t((w + 3) / 4) * size_t((h + 3) / 4) * 16; }
int levelCount(int w, int h) { int n = 1; while (w > 1 || h > 1) w = std::max(1, w / 2), h = std::max(1, h / 2), ++n; return n; }

void halve(ImageData& im) {
  const auto& lin = toLinear();
  const auto& enc = toSrgb();
  const int w = std::max(1, im.width / 2), h = std::max(1, im.height / 2);
  std::vector<unsigned char> out(size_t(w) * size_t(h) * 4);
  for (int y = 0; y < h; ++y) {
    const unsigned char* r0 = &im.bytes[size_t(y * 2) * size_t(im.width) * 4];
    const unsigned char* r1 = &im.bytes[size_t(std::min(y * 2 + 1, im.height - 1)) * size_t(im.width) * 4];
    unsigned char* d = &out[size_t(y) * size_t(w) * 4];
    for (int x = 0; x < w; ++x, d += 4) {
      const size_t a = size_t(x) * 8, b = size_t(std::min(x * 2 + 1, im.width - 1)) * 4;
      for (size_t c = 0; c < 4; ++c) {
        if (im.srgb && c < 3) d[c] = enc[size_t((lin[r0[a + c]] + lin[r0[b + c]] + lin[r1[a + c]] + lin[r1[b + c]]) * (.25f * float(enc.size() - 1)) + .5f)];
        else d[c] = (unsigned char)((r0[a + c] + r0[b + c] + r1[a + c] + r1[b + c] + 2) / 4);
      }
    }
  }
  im.width = w; im.height = h; im.bytes.swap(out);
}

void pack(ImageData& im, bool compress) {
  if (im.bytes.empty() || im.levels > 1) return;
  const Pixels f = !compress ? Pixels::Rgba : im.use == ImageData::Use::Any ? Pixels::Bc7 : Pixels::Bc5;
  const int width = im.width, height = im.height, levels = levelCount(width, height), a = im.use == ImageData::Use::Surface ? 1 : 0;
  size_t total = 0;
  for (int i = 0; i < levels; ++i) total += levelBytes(f, std::max(1, width >> i), std::max(1, height >> i));
  std::vector<unsigned char> all(total);
  unsigned char* to = all.data();
  for (int i = 0; i < levels; ++i) {
    if (i) halve(im);
    if (f == Pixels::Rgba) std::memcpy(to, im.bytes.data(), im.bytes.size()), to += im.bytes.size();
    else for (int y = 0; y < im.height; y += 4) for (int x = 0; x < im.width; x += 4, to += 16) {
      unsigned char px[64];
      for (int k = 0; k < 4; ++k) {
        const unsigned char* row = &im.bytes[size_t(std::min(y + k, im.height - 1)) * size_t(im.width) * 4];
        if (x + 4 <= im.width) std::memcpy(px + k * 16, row + size_t(x) * 4, 16);
        else for (int n = 0; n < 4; ++n) std::memcpy(px + k * 16 + n * 4, row + size_t(std::min(x + n, im.width - 1)) * 4, 4);
      }
      if (f == Pixels::Bc7) bc7(px, to); else bc4(px, a, to), bc4(px, a + 1, to + 8);
    }
  }
  im.width = width; im.height = height; im.levels = levels; im.format = f; im.bytes.swap(all);
}
}  // namespace vor
