#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) in vec4 vColor;
layout(location = 1) in float vAcross;
layout(location = 2) in float vZ;
layout(location = 0) out vec4 oColor;
void main() {
  float g = saturate(1.0 - vAcross * vAcross);
  float scene = viewDepth(textureLod(uDepth, gl_FragCoord.xy * F.screen.zw, 0.0).r);
  float fade = saturate((scene - vZ) / 0.12 + 0.3);
  float core = g * g * g * g;
  vec3 c = mix(vColor.rgb, vec3(luma(vColor.rgb)), core * 0.45);
  oColor = vec4(c * (vColor.a * fade * (g * g * 0.6 + core * 0.9)), 0.0);
}
