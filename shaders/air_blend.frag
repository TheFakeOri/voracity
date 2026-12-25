#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
// Brings the air to full resolution without bleeding over edges.
layout(set = 1, binding = 0) uniform sampler2D uIn;
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 oColor;
void main() {
  float z = viewDepth(textureLod(uDepth, vUv, 0.0).r);
  ivec2 size = textureSize(uIn, 0);
  vec2 p = vUv * vec2(size) - 0.5;
  ivec2 b = ivec2(floor(p));
  vec2 f = p - vec2(b);
  vec4 sum = vec4(0);
  float all_ = 0.0;
  for (int y = -1; y <= 2; ++y)
    for (int x = -1; x <= 2; ++x) {
      ivec2 q = clamp(b + ivec2(x, y), ivec2(0), size - 1);
      vec2 off = abs(vec2(x, y) - f);
      float zq = viewDepth(textureLod(uDepth, (vec2(q) * 2.0 + 1.5) * F.screen.zw, 0.0).r);
      float w = max(2.0 - off.x, 0.0) * max(2.0 - off.y, 0.0) / (0.15 + abs(zq - z)) + 1e-5;
      sum += texelFetch(uIn, q, 0) * w;
      all_ += w;
    }
  oColor = sum / all_;
}
