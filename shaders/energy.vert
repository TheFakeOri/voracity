#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
// Doorways, glowing clouds and orbs: a rectangle around each, which energy.frag fills.
struct E { vec4 posKind; vec4 shape; vec4 color; vec4 core; vec4 beyond; vec4 more; mat4 through; };
layout(set = 0, binding = 20, std430) readonly buffer Energies { E all_[]; };
layout(location = 0) out vec2 vQ;
layout(location = 1) out vec3 vWorld;
layout(location = 2) out vec3 vThrough;        // the same place at the other end, in the picture taken from there
layout(location = 3) flat out int vAt;
layout(location = 4) flat out float vLost;     // how much of it the fog of war takes
void main() {
  E e = all_[gl_InstanceIndex];
  vec2 q = vec2(gl_VertexIndex & 1, gl_VertexIndex >> 1) * 2.0 - 1.0;
  vec3 at = e.posKind.xyz, w;
  if (e.posKind.w < 0.5 || e.posKind.w == 3.0) {           // upright, leaning back a little
    float s = sin(e.shape.z), c = cos(e.shape.z), lean = 0.5;
    vec3 side = vec3(c, 0, -s), rise = normalize(vec3(-s * lean, 0.87, -c * lean));
    if (F.page.x > 0.0) side = vec3(1, 0, 0), rise = vec3(0, 0, -1);
    q *= 1.5;
    vec2 size = e.shape.xy * vec2(sqrt(max(e.shape.w, 0.0)), max(e.shape.w, 0.0));
    w = at + rise * (e.shape.y * 1.02) + side * q.x * size.x + rise * q.y * size.y;
  } else {
    vec3 right = vec3(F.view[0][0], F.view[1][0], F.view[2][0]), up = vec3(F.view[0][1], F.view[1][1], F.view[2][1]);
    q *= e.posKind.w == 2.0 ? 2.2 : 1.15;
    w = at + (right * q.x + up * q.y) * e.shape.x;
  }
  vQ = q;
  vWorld = w;
  vec4 there = e.through * vec4(w + e.beyond.xyz, 1.0);
  vThrough = there.xyw;
  vAt = gl_InstanceIndex;
  float rim;
  vLost = 0.75 * hiddenFromPlayer(at, 1.0, F.sight.xy, rim);
  gl_Position = F.vp[0] * vec4(w, 1.0);
}
