#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) in vec2 vQ;
layout(location = 1) flat in vec4 vColor;
layout(location = 2) in float vZ;
layout(location = 3) flat in float vSoft;
layout(location = 0) out vec4 oColor;
void main() {
  float r2 = dot(vQ, vQ);
  if (r2 >= 1.0) discard;
  float g = 1.0 - r2;
  g = g * g * (0.45 + 0.55 * g * g * g);
  float scene = viewDepth(textureLod(uDepth, gl_FragCoord.xy * F.screen.zw, 0.0).r);
  float fade = saturate((scene - vZ) / vSoft + 0.15) * saturate((vZ - 0.4) * 2.0);
  oColor = vec4(vColor.rgb * (vColor.a * g * fade), 0.0);
}
