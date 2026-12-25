#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "material.glsl"
// Coloured panes as the sun sees them: what they let through, and how far from the sun they are.
layout(location = 4) in vec4 vColor;
layout(location = 0) out vec4 oTint;
void main() {
  vec3 c = vColor.rgb * M.baseColor.rgb;
  oTint = vec4(c / max(max(c.r, max(c.g, c.b)), 1e-3) * vec3(1.15, 1.05, 1.15) * 0.9 + 0.06, gl_FragCoord.z);
}
