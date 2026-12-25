#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) in vec2 vQ;
layout(location = 1) flat in vec4 vColor;
layout(location = 2) in float vZ;
layout(location = 3) flat in float vSoft;
layout(location = 4) flat in vec4 vUv;     // a picture, or zero for a soft spot of light
layout(location = 5) flat in float vPixels;
layout(location = 0) out vec4 oColor;
void main() {
  if (vUv.z > 0.0) {
    float depth = viewDepth(textureLod(uDepth, gl_FragCoord.xy * F.screen.zw, 0.0).r);
    vec4 t = picture(vUv, vQ * 0.5 + 0.5, vec2(vPixels));
    oColor = vec4(t.rgb * vColor.rgb, t.a) * (vColor.a * saturate((depth - vZ) / vSoft + 0.1));
    return;
  }
  float r2 = dot(vQ, vQ);
  if (r2 >= 1.0) discard;
  float g = 1.0 - r2;
  g = g * g * (0.45 + 0.55 * g * g * g);
  float scene = viewDepth(textureLod(uDepth, gl_FragCoord.xy * F.screen.zw, 0.0).r);
  float fade = saturate((scene - vZ) / vSoft + 0.15) * saturate((vZ - 0.4) * 2.0);
  oColor = vec4(vColor.rgb * (vColor.a * g * fade), 0.0);
}
