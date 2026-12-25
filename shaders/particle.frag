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
  if (vUv.z < 0.0) {
    float h = vQ.y * 0.5 + 0.5, t = F.eyeTime.w * 1.0 + vUv.x;
    vec3 at = vec3(vQ.x * 2.4, h * 2.4 - t * 2.3, t * 0.55 + vUv.x * 3.0);
    float n = valueNoise(at) * 0.55 + valueNoise(at * vec3(2.3, 2.0, 1.7) + 4.7) * 0.30 + valueNoise(at * vec3(5.1, 4.0, 2.0) + 9.2) * 0.15;
    float x = vQ.x + (valueNoise(vec3(h * 1.8 - t * 1.7, t * 0.4, vUv.x)) - 0.5) * 1.3 * h;   // licks from side to side
    float wide = 0.95 * sqrt(saturate(h * 7.0)) * pow(saturate(1.0 - h * 0.92), 0.55);
    float body = saturate(1.0 - abs(x) / max(wide, 1e-3)) * smoothstep(0.0, 0.12, h);
    float hot = saturate(pow(body, 0.7) * 1.15 - smoothstep(0.25, 0.72, 1.0 - n) * (0.30 + 1.25 * h));
    if (hot <= 0.0) discard;
    vec3 c = mix(vec3(0.62, 0.075, 0.008), vec3(1.0, 0.36, 0.055), smoothstep(0.0, 0.30, hot));
    c = mix(c, vec3(1.0, 0.80, 0.42), smoothstep(0.40, 1.0, hot)) * (0.7 + 1.3 * hot);
    float scene = viewDepth(textureLod(uDepth, gl_FragCoord.xy * F.screen.zw, 0.0).r);
    float a = smoothstep(0.0, 0.16, hot) * saturate((scene - vZ) / vSoft + 0.25) * vColor.a;
    oColor = vec4(c * vColor.rgb * a, a * 0.55);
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
