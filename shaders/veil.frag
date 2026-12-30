#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
// Where the fog of war is settled for a whole square of the ground, seen from above: 0 nothing hides any of it, 1 one wall hides it all, 0.5 it has to be looked at closely.
// Most of the picture is one or the other, and hiddenFromPlayer needn't go through the walls there. Being unsure is always allowed, being wrong never.
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 oColor;
void main() {
  vec2 a = F.vision.xy, b = F.veil.xy + (vUv * 2.0 - 1.0) * F.veil.z, d = b - a;
  float len = length(d), h = F.veil.w, state = 0.0;            // h: from the middle of a square to its corner
  oColor = vec4(0.5);
  if (len < 4.0 * h) return;
  vec2 u = d / len, n = vec2(-u.y, u.x);
  for (int word = 0; word < 2; ++word) for (uint mask = F.sight[word]; mask != 0u; mask &= mask - 1u) {
    Occluder o = F.occluders[word * 32 + findLSB(mask)];
    vec2 rel = o.shape.xy - a;
    bool circle = o.shape.w < 0.0;
    float size = circle ? o.shape.z : length(o.shape.zw), t = dot(rel, u), side = abs(dot(rel, n)), wide = size;
    // How far all of this can shift between two places in the square.
    float slack = h * (1.0 + (max(t, 0.0) + (circle ? 0.0 : size)) / (len - h)) + 0.01;
    if (t < -slack || t > len + 0.25 + slack + h) continue;
    if (!circle) {
      vec2 z = o.more.xy, x = vec2(z.y, -z.x);
      if (abs(dot(rel, x)) < o.shape.z && abs(dot(rel, z)) < o.shape.w) continue;      // the player stands in it
      wide = abs(dot(n, x)) * o.shape.z + abs(dot(n, z)) * o.shape.w;
    } else if (dot(rel, rel) < size * size) continue;
    float soft = 0.05 + 0.05 * (max(len - t, 0.0) + slack + h);
    if (side - wide - slack > soft) continue;
    if (wide - side - slack > soft && t > slack && len - t - size > slack + h) { oColor = vec4(1); return; }
    state = 0.5;
  }
  oColor = vec4(state);
}
