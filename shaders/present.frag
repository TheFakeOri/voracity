#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(set = 1, binding = 0) uniform sampler2D uLdr;
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 oColor;
void main() {
  vec3 c = textureLod(uLdr, vUv, 0.0).rgb;
  if (PC.pcU.x != 0u) c = mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), greaterThan(c, vec3(0.04045)));  // the target encodes sRGB again
  oColor = vec4(c, 1.0);
}
