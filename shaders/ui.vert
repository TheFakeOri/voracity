#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
struct U { vec4 rect; vec4 color; vec4 uv; vec4 p; vec4 color2; vec4 q; };  // p: radius, radial, icon, kind (0 shape, 1 glyph); q: skew, border, softness, way of the fade
layout(set = 0, binding = 11, std430) readonly buffer Ui { U items[]; };
layout(location = 0) out vec2 vPos;
layout(location = 1) out vec2 vUv;
layout(location = 2) flat out uint vId;
void main() {
  U u = items[gl_InstanceIndex];
  vec2 q = vec2(gl_VertexIndex & 1, gl_VertexIndex >> 1);
  vec2 grow = u.p.w > 0.5 ? vec2(0) : vec2(1 + u.q.z * 1.6) + vec2(abs(u.q.x), 0);          // room for soft and slanted edges
  vec2 p = mix(u.rect.xy - grow, u.rect.xy + u.rect.zw + grow, q);
  vPos = p - u.rect.xy;
  vUv = mix(u.uv.xy, u.uv.zw, q);
  vId = gl_InstanceIndex;
  gl_Position = vec4(p * F.window.zw * 2.0 - 1.0, 0.0, 1.0);
}
