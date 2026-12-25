#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(set = 1, binding = 0) uniform sampler2D uIn;
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 oColor;
vec3 S(float x, float y) { return textureLod(uIn, vUv + vec2(x, y) * PC.pcA.xy, 0.0).rgb; }
void main() {
  vec3 o = S(0, 0) * 4.0 + (S(-1, 0) + S(1, 0) + S(0, -1) + S(0, 1)) * 2.0 + S(-1, -1) + S(1, -1) + S(-1, 1) + S(1, 1);
  oColor = vec4(o / 16.0 * PC.pcA.z, 1.0);
}
