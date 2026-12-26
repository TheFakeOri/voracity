#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
// Used unchanged by the shadow, depth and colour passes so that positions match exactly.
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec4 aNormal;
layout(location = 2) in vec4 aTangent;
layout(location = 3) in vec4 aUv;
layout(location = 4) in vec4 aColor;
#ifdef SKINNED
layout(location = 5) in uvec4 aJoints;
layout(location = 6) in vec4 aWeights;
#endif
layout(location = 0) out vec3 vWorld;
layout(location = 1) out vec3 vNormal;
layout(location = 2) out vec4 vTangent;
layout(location = 3) out vec4 vUv;
layout(location = 4) out vec4 vColor;
layout(location = 5) out vec3 vLocal;
layout(location = 6) flat out uint vInst;
invariant gl_Position;

void main() {
  InstanceRec r = inst[gl_InstanceIndex];
  vec4 r0 = r.row0, r1 = r.row1, r2 = r.row2;
#ifdef SKINNED
  uvec4 j = r.misc.x + aJoints * 3u;
  vec4 s0 = jointRows[j.x] * aWeights.x + jointRows[j.y] * aWeights.y + jointRows[j.z] * aWeights.z + jointRows[j.w] * aWeights.w;
  vec4 s1 = jointRows[j.x + 1u] * aWeights.x + jointRows[j.y + 1u] * aWeights.y + jointRows[j.z + 1u] * aWeights.z + jointRows[j.w + 1u] * aWeights.w;
  vec4 s2 = jointRows[j.x + 2u] * aWeights.x + jointRows[j.y + 2u] * aWeights.y + jointRows[j.z + 2u] * aWeights.z + jointRows[j.w + 2u] * aWeights.w;
  vec4 m0 = r0.x * s0 + r0.y * s1 + r0.z * s2; m0.w += r0.w;
  vec4 m1 = r1.x * s0 + r1.y * s1 + r1.z * s2; m1.w += r1.w;
  vec4 m2 = r2.x * s0 + r2.y * s1 + r2.z * s2; m2.w += r2.w;
  r0 = m0; r1 = m1; r2 = m2;
#endif
  vec4 p = vec4(aPos, 1.0);
  vec3 world = vec3(dot(r0, p), dot(r1, p), dot(r2, p));
#ifndef SKINNED
  if (KIND(r) == 2u && PC.pcU.x == 0u) {   // leaves and grass lean with slow gusts and flutter; the foot stays put, and so does the shadow, which is kept
    float h = clamp(world.y - r1.w, 0.0, 1.0), t = F.eyeTime.w, phase = dot(world.xz, vec2(0.45, 0.31));
    float gust = sin(t * 1.1 + phase) * 0.6 + sin(t * 2.3 + phase * 2.7) * 0.4;
    world.xz += (vec2(0.055, 0.03) * (0.5 + gust) + 0.012 * vec2(sin(t * 6.1 + world.x * 9.0), cos(t * 5.3 + world.z * 8.0))) * h * sqrt(h);
  }
#endif
  // Cofactor matrix: the inverse transpose up to a scale, which carries normals through any scaling.
  vec3 c0 = cross(r1.xyz, r2.xyz), c1 = cross(r2.xyz, r0.xyz), c2 = cross(r0.xyz, r1.xyz);
  float det = dot(r0.xyz, c0);
  float s = det < 0.0 ? -1.0 : 1.0;
  vec3 n = vec3(dot(c0, aNormal.xyz), dot(c1, aNormal.xyz), dot(c2, aNormal.xyz)) * s;
  float nl = length(n);
  vNormal = nl > 0.0 ? n / nl : vec3(0, 1, 0);
  vec3 t = vec3(dot(r0.xyz, aTangent.xyz), dot(r1.xyz, aTangent.xyz), dot(r2.xyz, aTangent.xyz));
  float tl = length(t);
  vTangent = vec4(tl > 0.0 ? t / tl : vec3(1, 0, 0), aTangent.w * s);
  vWorld = world;
  vUv = aUv;
  vColor = aColor;
  vLocal = aPos * r.rimScale.w;
  vInst = gl_InstanceIndex;
  gl_Position = F.vp[PC.pcU.x] * vec4(world, 1.0);
  if (PC.pcU.x == 0u && IN_HAND(r)) gl_Position.z *= 0.04;       // the first bit of the depth is kept for these
  if (PC.pcU.x == 0u && THROUGH(r)) gl_Position.z = gl_Position.z * 0.04 + gl_Position.w * 0.045;
}
