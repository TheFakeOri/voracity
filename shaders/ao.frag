#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
// Ground-truth style horizon AO at half resolution. Noise repeats every 4x4 pixels and the blur removes it.
// g: how far away this spot is, so that whoever brings this or the air to full resolution finds both in one place.
layout(location = 0) out vec4 oAo;
const float RADIUS = 0.75;
vec3 viewPos(vec2 uv) {
  float z = viewDepth(textureLod(uDepth, uv, 0.0).r);
  vec2 n = uv * 2.0 - 1.0;
  return vec3(n.x / F.proj[0][0], n.y / F.proj[1][1], -1.0) * z;
}
vec3 closest(vec3 a, vec3 b) { return dot(a, a) < dot(b, b) ? a : b; }
void main() {
  vec2 px = F.screen.zw;
  vec2 uv = (floor(gl_FragCoord.xy) * 2.0 + 1.0) * px;
  uv = (floor(uv * F.screen.xy) + 0.5) * px;
  float d0 = textureLod(uDepth, uv, 0.0).r;
  float away = viewDepth(d0);
  if (d0 >= 1.0) { oAo = vec4(1, away, 0, 0); return; }
  vec3 P = viewPos(uv);
  vec3 ex = closest(viewPos(uv + vec2(px.x, 0)) - P, P - viewPos(uv - vec2(px.x, 0)));
  vec3 ey = closest(viewPos(uv + vec2(0, px.y)) - P, P - viewPos(uv - vec2(0, px.y)));
  vec3 N = normalize(cross(ex, ey));
  vec3 V = normalize(-P);
  if (dot(N, V) < 0.0) N = -N;
  P += N * (0.004 * length(P) * 0.1);
  float pixels = RADIUS * abs(F.proj[1][1]) * 0.5 * F.screen.y / -P.z;
  if (pixels < 2.0) { oAo = vec4(1, away, 0, 0); return; }
  pixels = min(pixels, 0.2 * F.screen.y);
  ivec2 ip = ivec2(gl_FragCoord.xy) & 3;
  float noiseA = float(((ip.x + ip.y) & 3) * 4 + (ip.x & 3)) / 16.0;
  float noiseB = float((ip.y - ip.x) & 3) / 4.0;
  int SLICES = int(F.detail.z), STEPS = int(F.detail.w);
  float vis = 0.0;
  for (int s = 0; s < SLICES; ++s) {
    float phi = PI / float(SLICES) * (float(s) + noiseA);
    vec2 dir = vec2(cos(phi), sin(phi));
    vec3 dirV = vec3(dir.x * sign(F.proj[0][0]), dir.y * sign(F.proj[1][1]), 0.0);
    vec3 orth = dirV - dot(dirV, V) * V;
    vec3 axis = normalize(cross(dirV, V));
    vec3 pn = N - axis * dot(N, axis);
    float pl = length(pn);
    float gamma = sign(dot(orth, pn)) * acos(clamp(dot(pn, V) / max(pl, 1e-4), -1.0, 1.0));
    vec2 h = vec2(-1.0);
    for (int side = 0; side < 2; ++side) {
      float sg = side == 0 ? -1.0 : 1.0;
      for (int i = 0; i < STEPS; ++i) {
        float t = (float(i) + noiseB + 0.25) / float(STEPS);
        vec2 suv = uv + dir * sg * max(t * t * pixels, float(i) + 1.0) * px;
        vec3 D = viewPos(suv) - P;
        float len = length(D);
        float c = dot(D, V) / max(len, 1e-4);
        float w = saturate(1.0 - (len / RADIUS) * (len / RADIUS));
        h[side] = max(h[side], mix(-1.0, c, w));
      }
    }
    float h0 = -acos(clamp(h.x, -1.0, 1.0)), h1 = acos(clamp(h.y, -1.0, 1.0));
    h0 = gamma + max(h0 - gamma, -PI * 0.5);
    h1 = gamma + min(h1 - gamma, PI * 0.5);
    float cg = cos(gamma), sg = sin(gamma);
    vis += pl * 0.25 * ((-cos(2.0 * h0 - gamma) + cg + 2.0 * h0 * sg) + (-cos(2.0 * h1 - gamma) + cg + 2.0 * h1 * sg));
  }
  vis = saturate(vis / float(SLICES));
  oAo = vec4(pow(vis, 1.35), away, 0, 0);
}
