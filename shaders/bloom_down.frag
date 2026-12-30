#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(set = 1, binding = 0) uniform sampler2D uIn;
layout(constant_id = 1) const uint LEVEL = 2u;   // as in forward.frag
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 oColor;
vec3 S(float x, float y) { return textureLod(uIn, vUv + vec2(x, y) * PC.pcA.xy, 0.0).rgb; }
vec3 karis(vec3 a, vec3 b, vec3 c, vec3 d) {
  vec4 w = vec4(1.0 / (1.0 + luma(a)), 1.0 / (1.0 + luma(b)), 1.0 / (1.0 + luma(c)), 1.0 / (1.0 + luma(d)));
  return (a * w.x + b * w.y + c * w.z + d * w.w) / (w.x + w.y + w.z + w.w);
}
void main() {
  if (LEVEL == 0u) {      // four looks between the pixels take in all sixteen just the same, only with a harder edge
    vec3 j = S(-1, 1), k = S(1, 1), l = S(-1, -1), m = S(1, -1), o = PC.pcU.x == 0u ? karis(j, k, l, m) * F.params.y : (j + k + l + m) * 0.25;
    if (PC.pcU.x == 0u) {
      float br = max(o.r, max(o.g, o.b)), soft = clamp(br - 0.6, 0.0, 1.0);
      o = min(o * max(soft * soft * 0.25, br - 1.1) / max(br, 1e-4), vec3(60.0));
    }
    oColor = vec4(max(o, vec3(0)), 1.0);
    return;
  }
  vec3 a = S(-2, 2), b = S(0, 2), c = S(2, 2), d = S(-2, 0), e = S(0, 0), f = S(2, 0), g = S(-2, -2), h = S(0, -2), i = S(2, -2);
  vec3 j = S(-1, 1), k = S(1, 1), l = S(-1, -1), m = S(1, -1);
  vec3 o;
  if (PC.pcU.x == 0u) {
    o = karis(j, k, l, m) * 0.5 + (karis(a, b, d, e) + karis(b, c, e, f) + karis(d, e, g, h) + karis(e, f, h, i)) * 0.125;
    o *= F.params.y;                                     // exposure first: the threshold is about what looks bright
    float br = max(o.r, max(o.g, o.b)), soft = clamp(br - 0.6, 0.0, 1.0);
    o *= max(soft * soft * 0.25, br - 1.1) / max(br, 1e-4);
    o = min(o, vec3(60.0));
  } else o = e * 0.125 + (a + c + g + i) * 0.03125 + (b + d + f + h) * 0.0625 + (j + k + l + m) * 0.125;
  oColor = vec4(max(o, vec3(0)), 1.0);
}
