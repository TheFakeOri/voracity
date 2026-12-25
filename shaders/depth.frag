#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "material.glsl"
// Depth-only pass for cut-out materials, the solid core of blended ones, and dissolving instances.
// Coverage goes to the MSAA mask, so cut-out edges are anti-aliased; the colour pass then tests for EQUAL depth.
layout(constant_id = 0) const int SAMPLES = 1;
layout(location = 0) in vec3 vWorld;
layout(location = 3) in vec4 vUv;
layout(location = 4) in vec4 vColor;
layout(location = 5) in vec3 vLocal;
layout(location = 6) flat in uint vInst;

void main() {
  float cover = 1.0;
  float a = texture(uBase, uvFor(0, vUv)).a * M.baseColor.a * vColor.a;
  if (M.flags.x == 1u) cover = saturate((a - M.mr.w) / max(fwidth(a), 1e-3) + 0.5);
  else if (M.flags.x == 2u && a < (PC.pcU.x == 1u ? 0.5 : 0.98)) discard;
  float d = inst[vInst].flashDissolve.w;
  if (d > 0.0) {
    float n = dissolveNoise(vLocal);
    float w = max(fwidth(n), 1e-3);
    cover = min(cover, saturate((n - d * (1.0 + w)) / w + 0.5));
    if (d >= 1.0) discard;
  }
  float solid = d < 0.0 && PC.pcU.x == 0u ? solidBefore(vWorld) : 1.0;
  float grain = fract(52.9829189 * fract(dot(floor(gl_FragCoord.xy), vec2(0.06711056, 0.00583715))));
  int k = int(cover * float(SAMPLES) + 0.5);
  if (solid < 1.0) k = min(k, int(solid * float(SAMPLES) + grain));
  if (k == 0) discard;
  gl_SampleMask[0] = (1 << k) - 1;
}
