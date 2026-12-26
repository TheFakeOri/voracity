#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) in vec4 vColor;
layout(location = 1) in float vAcross;
layout(location = 2) in float vZ;
layout(location = 3) in vec3 vCut;
layout(location = 4) flat in vec4 vTint;
layout(location = 0) out vec4 oColor;
void main() {
  float scene = viewDepth(textureLod(uDepth, gl_FragCoord.xy * F.screen.zw, 0.0).r);
  float fade = saturate((scene - vZ) / 0.12 + 0.3);
  if (vCut.y > 0.0) {                                            // the sweep of a blade
    float v = vAcross * 0.5 + 0.5, u = vCut.x, worn = vCut.y - 1.0;
    float n = valueNoise(vec3(v * 8.0 + vCut.z, u * 2.6 + vCut.z, 0.5)) * 0.6 + valueNoise(vec3(v * 21.0, u * 5.0 + vCut.z, 7.5)) * 0.4;   // long strips that follow the swing
    float keep = smoothstep(worn * 1.15 - 0.16, worn * 1.15 + 0.05, n * 0.55 + v * 0.45);
    n = smoothstep(0.24, 0.78, n);
    float body = smoothstep(0.02, 0.9, v) * (0.35 + 0.65 * n) * (1.0 - smoothstep(0.93, 1.0, v)) * smoothstep(0.0, 0.55, u) * keep;
    float edge = (v - 0.9) / (v > 0.9 ? 0.035 : 0.07);
    edge = exp(-edge * edge) * smoothstep(0.0, 0.7, u) * mix(1.0, keep, 0.7);
    vec3 c = vTint.rgb * (body * 0.62) + vColor.rgb * (edge + body * body * 0.16);
    float a = vColor.a * fade;
    oColor = vec4(c * a, body * vTint.a * a);
    return;
  }
  float g = saturate(1.0 - vAcross * vAcross);
  float core = g * g * g * g;
  vec3 c = mix(vColor.rgb, vec3(luma(vColor.rgb)), core * 0.45);
  oColor = vec4(c * (vColor.a * fade * (g * g * 0.6 + core * 0.9)), 0.0);
}
