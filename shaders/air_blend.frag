#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
// Brings the air to full resolution without bleeding over edges.
layout(set = 1, binding = 0) uniform sampler2D uIn;
layout(set = 1, binding = 1) uniform sampler2D uFar;   // see ao.frag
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
  for (int y = -1; y <= 1; y += 2)
    for (int x = -1; x <= 1; x += 2) {      // four times a block of 2 x 2
      vec4 far = textureGather(uFar, (vec2(b + ivec2(x, y)) + 1.0) / vec2(size), 1);
      for (int i = 0; i < 4; ++i) {
        ivec2 o = ivec2(x, y) + ivec2(i == 1 || i == 2, i < 2);      // the order in which textureGather returns them
        vec2 off = abs(vec2(o) - f);
        float w = max(2.0 - off.x, 0.0) * max(2.0 - off.y, 0.0) / (0.15 + abs(far[i] - z)) + 1e-5;
        sum += texelFetch(uIn, clamp(b + o, ivec2(0), size - 1), 0) * w;
        all_ += w;
      }
    }
  oColor = sum / all_;
}
