#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(set = 1, binding = 0) uniform sampler2D uHdr;
layout(set = 1, binding = 1) uniform sampler2D uBloom;
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 oColor;
// ACES fitted by Stephen Hill (MIT licence).
vec3 aces(vec3 c) {
  c = vec3(dot(c, vec3(0.59719, 0.35458, 0.04823)), dot(c, vec3(0.07600, 0.90834, 0.01566)), dot(c, vec3(0.02840, 0.13383, 0.83777)));
  c = (c * (c + 0.0245786) - 0.000090537) / (c * (0.983729 * c + 0.4329510) + 0.238081);
  return saturate(vec3(dot(c, vec3(1.60475, -0.53108, -0.07367)), dot(c, vec3(-0.10208, 1.10813, -0.00605)), dot(c, vec3(-0.00327, -0.07276, 1.07602))));
}
vec3 toSrgb(vec3 c) { return mix(c * 12.92, 1.055 * pow(max(c, vec3(0)), vec3(1.0 / 2.4)) - 0.055, greaterThan(c, vec3(0.0031308))); }
void main() {
  vec3 c = textureLod(uHdr, vUv, 0.0).rgb * F.params.y + textureLod(uBloom, vUv, 0.0).rgb * 0.11;
  vec2 q = vUv * 2.0 - 1.0;
  float r2 = dot(q, q) * 0.5;
  c *= 1.0 - F.params.z * smoothstep(0.15, 1.0, r2) * 1.6 * (1.0 - 0.35 * F.params.z);
  c = aces(c * 1.35);
  float l = luma(c);
  c = mix(vec3(l), c, 1.14);
  c = saturate(c * mix(vec3(0.95, 0.99, 1.06), vec3(1.035, 1.0, 0.94), smoothstep(0.02, 0.55, l)));   // cool shadows, warm lights
  float hurt = saturate(F.params.w);
  if (hurt > 0.0) {
    vec2 e = abs(q);
    float edge = smoothstep(0.58, 1.22, pow(pow(e.x, 5.0) + pow(e.y, 5.0), 0.2) + 0.12 * r2);
    c = mix(c, vec3(0.34, 0.006, 0.005) + c * vec3(0.55, 0.06, 0.05), edge * hurt);
    c = mix(c, vec3(luma(c)) * vec3(1.15, 0.9, 0.9), 0.25 * hurt);
  }
  c = toSrgb(c);
  // Triangular noise of one 8-bit step hides banding in dark gradients.
  vec2 p = gl_FragCoord.xy + fract(F.eyeTime.w) * 61.0;
  vec3 n1 = fract(52.9829189 * fract(vec3(dot(p, vec2(0.06711056, 0.00583715)), dot(p + 17.3, vec2(0.06711056, 0.00583715)), dot(p + 41.7, vec2(0.06711056, 0.00583715)))));
  vec3 n2 = fract(52.9829189 * fract(vec3(dot(p.yx + 7.1, vec2(0.06711056, 0.00583715)), dot(p.yx + 29.9, vec2(0.06711056, 0.00583715)), dot(p.yx + 53.2, vec2(0.06711056, 0.00583715)))));
  oColor = vec4(c + (n1 + n2 - 1.0) / 255.0, 1.0);
}
