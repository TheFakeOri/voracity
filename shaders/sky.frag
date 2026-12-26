#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(constant_id = 1) const uint LEVEL = 2u;   // as in forward.frag
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 oColor;
void main() {
  vec3 d = normalize(worldFromDepth(vUv, 1.0) - F.eyeTime.xyz);
  vec3 sky = textureLod(uEnv, d, 2.0).rgb * F.sky.rgb * F.params.x;
  // Below the horizon there is only the void around the arena, which is fog.
  oColor = vec4(mix(F.fog.rgb * (0.75 + 0.25 * saturate(1.0 + d.y)), sky, smoothstep(-0.05, 0.25, d.y)), 1.0);
  if (LEVEL == 0u) { vec4 air = haze(F.eyeTime.xyz + d * 70.0); oColor.rgb = oColor.rgb * (1.0 - air.a) + air.rgb; }
}
