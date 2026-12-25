#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
// Averages samples after a reversible tonemap, so edges against very bright pixels stay smooth.
layout(set = 1, binding = 0) uniform sampler2DMS uMs;
layout(constant_id = 0) const int SAMPLES = 4;
layout(location = 0) out vec4 oColor;
void main() {
  ivec2 p = ivec2(gl_FragCoord.xy);
  vec3 sum = vec3(0);
  float w = 0.0;
  for (int i = 0; i < SAMPLES; ++i) {
    vec3 c = texelFetch(uMs, p, i).rgb;
    float k = 1.0 / (1.0 + luma(c) * F.params.y);
    sum += c * k;
    w += k;
  }
  oColor = vec4(sum / w, 1.0);
}
