#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(set = 1, binding = 0) uniform sampler2D uEquirect;
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 oColor;
vec3 faceDir(uint f, vec2 uv) {
  vec2 p = uv * 2.0 - 1.0;
  if (f == 0u) return vec3(1, -p.y, -p.x);
  if (f == 1u) return vec3(-1, -p.y, p.x);
  if (f == 2u) return vec3(p.x, 1, p.y);
  if (f == 3u) return vec3(p.x, -1, -p.y);
  if (f == 4u) return vec3(p.x, -p.y, 1);
  return vec3(-p.x, -p.y, -1);
}
vec3 env(vec3 d, float lod) { return min(textureLod(uEquirect, vec2(atan(d.z, d.x) / (2.0 * PI) + 0.5, acos(clamp(d.y, -1.0, 1.0)) / PI), lod).rgb, vec3(40.0)); }
float vdc(uint b) { return float(bitfieldReverse(b)) * 2.3283064365386963e-10; }
void main() {
  vec3 N = normalize(faceDir(PC.pcU.x, vUv));
  float rough = PC.pcA.x;
  vec2 size = vec2(textureSize(uEquirect, 0));
  float texel = 2.0 * PI * PI / (size.x * size.y);
  float faceTexel = 4.0 * PI / (6.0 * PC.pcA.y * PC.pcA.y);
  float minLod = max(0.5 * log2(faceTexel / texel), 0.0);
  if (rough < 0.01) { oColor = vec4(env(N, minLod), 1.0); return; }
  vec3 up = abs(N.y) < 0.99 ? vec3(0, 1, 0) : vec3(1, 0, 0);
  vec3 T = normalize(cross(up, N)), B = cross(N, T);
  float a = rough * rough, a2 = a * a;
  const uint COUNT = 96u;
  vec3 sum = vec3(0);
  float w = 0.0;
  for (uint i = 0u; i < COUNT; ++i) {
    float u = (float(i) + 0.5) / float(COUNT), v = vdc(i);
    float ct = sqrt((1.0 - u) / (1.0 + (a2 - 1.0) * u)), st = sqrt(1.0 - ct * ct);
    vec3 h = T * (st * cos(2.0 * PI * v)) + B * (st * sin(2.0 * PI * v)) + N * ct;
    vec3 l = 2.0 * dot(N, h) * h - N;
    float ndl = dot(N, l);
    if (ndl <= 0.0) continue;
    float d = ct * ct * (a2 - 1.0) + 1.0;
    float pdf = a2 / (PI * d * d) * 0.25;
    float lod = max(0.5 * log2(1.0 / (float(COUNT) * pdf * texel)) + 1.0, minLod);
    sum += env(l, lod) * ndl;
    w += ndl;
  }
  oColor = vec4(sum / max(w, 1e-4), 1.0);
}
