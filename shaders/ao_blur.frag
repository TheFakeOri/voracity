#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
// Depth-aware upsample to full resolution; the 4x4 half-res footprint cancels the noise pattern.
layout(set = 1, binding = 0) uniform sampler2D uIn;
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 oAo;
void main() {
  float d = textureLod(uDepth, vUv, 0.0).r;
  if (d >= 1.0) { oAo = vec4(1); return; }
  float z = viewDepth(d);
  float gx = dFdx(z), gy = dFdy(z);
  if (abs(gx) > 0.02 * z) gx = 0.0;
  if (abs(gy) > 0.02 * z) gy = 0.0;
  ivec2 size = textureSize(uIn, 0);
  vec2 p = vUv * vec2(size) - 0.5;
  ivec2 b = ivec2(floor(p));
  vec2 f = p - vec2(b);
  float sum = 0.0, wsum = 0.0;
  for (int y = -2; y <= 2; ++y)
    for (int x = -2; x <= 2; ++x) {
      ivec2 q = clamp(b + ivec2(x, y), ivec2(0), size - 1);
      vec2 quv = (vec2(q) * 2.0 + 1.5) * F.screen.zw;   // the full-res pixel this sample was computed at
      vec2 off = vec2(x, y) - f;
      // Weights slide with the pixel so that exactly four texels fit in each direction.
      vec2 wt = clamp(2.5 - abs(off + 0.0), 0.0, 1.0);
      float zq = viewDepth(textureLod(uDepth, quv, 0.0).r);
      float expect = z + (gx * off.x + gy * off.y) * 2.0;
      float w = wt.x * wt.y * exp2(-abs(zq - expect) * 14.0) + 1e-5;
      sum += texelFetch(uIn, q, 0).r * w;
      wsum += w;
    }
  oAo = vec4(sum / wsum);
}
