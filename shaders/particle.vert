#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
struct P { vec4 posSize; vec4 color; vec4 velStretch; vec4 uv; };
layout(set = 0, binding = 8, std430) readonly buffer Particles { P parts[]; };
layout(location = 0) out vec2 vQ;
layout(location = 1) flat out vec4 vColor;
layout(location = 2) out float vZ;
layout(location = 3) flat out float vSoft;
layout(location = 4) flat out vec4 vUv;
layout(location = 5) flat out float vPixels;
void main() {
  P p = parts[gl_InstanceIndex];
  vec2 q = vec2(gl_VertexIndex & 1, gl_VertexIndex >> 1) * 2.0 - 1.0;
  vec3 right = vec3(F.view[0][0], F.view[1][0], F.view[2][0]), up = vec3(F.view[0][1], F.view[1][1], F.view[2][1]);
  float len = p.posSize.w;
  if (p.velStretch.w < 0.0) {                              // a picture: xy is the sine and cosine of its turn
    vec3 a = right * p.velStretch.y + up * p.velStretch.x, b = up * p.velStretch.y - right * p.velStretch.x;
    right = a; up = b;
  } else if (p.velStretch.w > 0.0) {
    vec2 v = vec2(dot(p.velStretch.xyz, right), dot(p.velStretch.xyz, up));
    float s = length(v);
    if (s > 1e-3) {
      vec3 a = (right * v.x + up * v.y) / s, b = (up * v.x - right * v.y) / s;
      right = a; up = b;
      len += s * p.velStretch.w;
    }
  }
  vec3 w = p.posSize.xyz + right * q.x * len + up * q.y * p.posSize.w;
  if (p.uv.z < 0.0) {                                      // a flame stands on its place and leans a little towards the eye
    vec3 rise = F.page.x > 0.0 ? up : normalize(vec3(0, 1, 0) + up * 0.75);
    w = p.posSize.xyz + right * q.x * p.posSize.w + rise * (q.y * 0.5 + 0.44) * p.posSize.w * 2.7;
  }
  vQ = q;
  float rim;
  vColor = vec4(p.color.rgb, p.color.a * (1.0 - 0.75 * hiddenFromPlayer(p.posSize.xyz, 1.0, F.sight.xy, rim)));   // fires and embers glow faintly through the fog of war
  vZ = -(F.view * vec4(w, 1.0)).z;
  vSoft = max(p.posSize.w * 0.6, 0.04);
  vUv = p.uv;
  vPixels = p.posSize.w / max(vZ, 0.1) * abs(F.proj[1][1]) * F.screen.y;
  gl_Position = F.vp[0] * vec4(w, 1.0);
}
