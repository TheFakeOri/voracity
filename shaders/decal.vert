#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
struct D { vec4 posDir; vec4 size; vec4 color; vec4 bounds; vec4 uv; uvec4 shape; };
layout(set = 0, binding = 9, std430) readonly buffer Decals { D decals[]; };
layout(location = 0) flat out uint vId;
void main() {
  D d = decals[gl_InstanceIndex];
  vec2 q = vec2(gl_VertexIndex & 1, gl_VertexIndex >> 1);
  vec2 l = mix(d.bounds.xy, d.bounds.zw, q);                      // x sideways, y forward
  vec2 fwd = d.posDir.zw, side = vec2(fwd.y, -fwd.x);
  vec2 w = d.posDir.xy + side * l.x + fwd * l.y;
  vId = gl_InstanceIndex;
  gl_Position = F.vp[0] * vec4(w.x, 0.0, w.y, 1.0);
}
