#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
struct T { vec4 posAcross; vec4 color; vec4 cut; };
layout(set = 0, binding = 10, std430) readonly buffer Trails { T verts[]; };
layout(location = 0) out vec4 vColor;
layout(location = 1) out float vAcross;
layout(location = 2) out float vZ;
layout(location = 3) out vec3 vCut;           // along, 1 + how worn (0 = a plain ribbon), seed
layout(location = 4) flat out vec4 vTint;     // and how much it covers
void main() {
  T v = verts[gl_VertexIndex];
  vColor = v.color;
  vAcross = v.posAcross.w;
  vCut = v.cut.xyz;
  vTint = unpackUnorm4x8(floatBitsToUint(v.cut.w));
  vZ = -(F.view * vec4(v.posAcross.xyz, 1.0)).z;
  gl_Position = F.vp[0] * vec4(v.posAcross.xyz, 1.0);
}
