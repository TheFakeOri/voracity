#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
struct T { vec4 posAcross; vec4 color; };
layout(set = 0, binding = 10, std430) readonly buffer Trails { T verts[]; };
layout(location = 0) out vec4 vColor;
layout(location = 1) out float vAcross;
layout(location = 2) out float vZ;
void main() {
  T v = verts[gl_VertexIndex];
  vColor = v.color;
  vAcross = v.posAcross.w;
  vZ = -(F.view * vec4(v.posAcross.xyz, 1.0)).z;
  gl_Position = F.vp[0] * vec4(v.posAcross.xyz, 1.0);
}
