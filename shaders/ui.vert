#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
struct U { vec4 rect; vec4 color; vec4 uv; vec4 p; vec4 color2; vec4 q; };  // p: radius, radial, icon, kind (0 shape, 1 glyph); q: skew, border, softness, way of the fade
layout(set = 0, binding = 11, std430) readonly buffer Ui { U items[]; };
layout(location = 0) out vec2 vPos;
layout(location = 1) out vec2 vUv;
layout(location = 2) flat out uint vId;
// What the interface does before somebody whose mind is gone: it sways, leans and runs like wax, all of it together, so that what belongs together stays together.
// p in heights of the screen.
vec2 swayed(vec2 p, float t) {
  vec2 a = vec2(sin(p.y * 8.3 + t * 1.13) + 0.8 * sin(p.x * 5.1 - t * 0.71), sin(p.x * 6.7 - t * 0.92) + 0.8 * sin(p.y * 5.9 + p.x * 3.1 + t * 1.27));
  float drip = pow(0.5 + 0.5 * sin(p.x * 13.0 + 1.7 * sin(p.x * 5.0 + t * 0.21)), 3.0) * (0.5 + 0.5 * sin(t * 0.43 + p.x * 2.0));
  return 0.0105 * a + vec2(0.0, 0.018 * drip);
}
void main() {
  U u = items[gl_InstanceIndex];
  vec2 q = F.bent.x > 0.0 ? vec2(float(gl_VertexIndex >> 1) / F.bent.z, gl_VertexIndex & 1) : vec2(gl_VertexIndex & 1, gl_VertexIndex >> 1);
  vec2 grow = u.p.w > 0.5 ? vec2(0) : vec2(1 + u.q.z * 1.6) + vec2(abs(u.q.x), 0);          // room for soft and slanted edges
  vec2 p = mix(u.rect.xy - grow, u.rect.xy + u.rect.zw + grow, q);
  vPos = p - u.rect.xy;
  vUv = mix(u.uv.xy, u.uv.zw, q);
  if (F.bent.x > 0.0 && u.rect.z < F.window.x * 0.9) {       // not what covers the whole screen
    float t = F.eyeTime.w * (0.3 + 0.7 * F.mind.w), h = F.window.y, much = F.bent.x * (0.35 + 0.65 * F.mind.w);
    if (u.p.w > 0.5) {                                       // and every letter has a mind of its own
      float own = float(gl_InstanceIndex % 61) * 2.399963, lean = (0.20 * sin(t * 1.9 + own) + 0.55 * F.bent.y * sin(own * 3.0)) * much, big = 1.0 + 0.16 * sin(t * 1.3 + own * 1.7) * much;
      vec2 c = u.rect.xy + 0.5 * u.rect.zw, d = (p - c) * big;
      p = c + vec2(d.x * cos(lean) - d.y * sin(lean), d.x * sin(lean) + d.y * cos(lean)) + vec2(sin(t * 2.3 + own * 2.0), cos(t * 1.7 + own)) * 0.09 * u.rect.w * much;
    }
    vec2 r = p / h, way = swayed(r, t) * (1.0 + 2.4 * F.bent.y);
    // The jerk turns each part of the screen around a point of its own.
    vec2 part = vec2(floor(r.x * 1.6 + 0.3), floor(r.y * 2.2)), c = (part + 0.5) / vec2(1.6, 2.2) - vec2(0.19, 0.0);
    float turn = F.bent.y * 0.10 * sin(part.x * 2.7 + part.y * 4.1 + floor(t * 0.4)) * smoothstep(0.42, 0.0, length(r - c));
    way += vec2(-(r - c).y, (r - c).x) * turn;
    p += way * h * much;
  }
  vId = gl_InstanceIndex;
  gl_Position = vec4(p * F.window.zw * 2.0 - 1.0, 0.0, 1.0);
}
