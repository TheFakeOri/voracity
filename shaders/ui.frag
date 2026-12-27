#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
struct U { vec4 rect; vec4 color; vec4 uv; vec4 p; vec4 color2; vec4 q; };   // see ui.vert
layout(set = 0, binding = 11, std430) readonly buffer Ui { U items[]; };
layout(set = 0, binding = 12) uniform sampler2D uFont;
layout(set = 0, binding = 19) uniform sampler2D uInset;      // the small second picture
layout(location = 0) in vec2 vPos;
layout(location = 1) in vec2 vUv;
layout(location = 2) flat in uint vId;
layout(location = 0) out vec4 oColor;
float box(vec2 p, vec2 b, float r) { vec2 d = abs(p) - b + r; return length(max(d, vec2(0))) + min(max(d.x, d.y), 0.0) - r; }
float seg(vec2 p, vec2 a, vec2 b) { vec2 d = b - a; return length(p - a - d * saturate(dot(p - a, d) / dot(d, d))); }
float tri(vec2 p, vec2 a, vec2 b, vec2 c) {
  vec2 e0 = b - a, e1 = c - b, e2 = a - c, v0 = p - a, v1 = p - b, v2 = p - c;
  vec2 q0 = v0 - e0 * saturate(dot(v0, e0) / dot(e0, e0)), q1 = v1 - e1 * saturate(dot(v1, e1) / dot(e1, e1)), q2 = v2 - e2 * saturate(dot(v2, e2) / dot(e2, e2));
  float s = sign(e0.x * e2.y - e0.y * e2.x);
  vec2 d = min(min(vec2(dot(q0, q0), s * (v0.x * e0.y - v0.y * e0.x)), vec2(dot(q1, q1), s * (v1.x * e1.y - v1.y * e1.x))), vec2(dot(q2, q2), s * (v2.x * e2.y - v2.y * e2.x)));
  return -sqrt(d.x) * sign(d.y);
}
// A fang: broad at the top, a curved point below.
float fang(vec2 p) {
  float side = length(vec2(abs(p.x), p.y) - vec2(2.184, 0.696)) - 2.2;
  float d = max(-side, -0.85 - p.y);
  return max(d, max(abs(p.x) - 0.7, p.y - 0.95));
}
// Icons live in [-1,1] with y down; the result is a distance in those units.
float icon(int id, vec2 p) {
  if (id == 0) {                                          // slash: a crescent blade stroke
    float outer = max(length(p - vec2(-0.12, 0.12)) - 0.88, 0.82 - length(p - vec2(-0.43, 0.43)));
    float inner = max(length(p - vec2(-0.40, 0.40)) - 0.56, 0.52 - length(p - vec2(-0.54, 0.54)));
    return min(outer, inner);
  }
  if (id == 1) {                                          // bolt
    float a = tri(p, vec2(0.30, -0.88), vec2(-0.52, 0.14), vec2(0.10, 0.14));
    float b = tri(p, vec2(-0.30, 0.88), vec2(0.52, -0.14), vec2(-0.10, -0.14));
    return min(a, b);
  }
  if (id == 2) {                                          // chevrons
    float d = 1e3;
    for (int i = 0; i < 3; ++i) {
      vec2 q = p - vec2(-0.5 + 0.46 * float(i), 0.0);
      d = min(d, max(seg(vec2(q.x, abs(q.y)), vec2(0.28, 0.0), vec2(-0.14, 0.52)) - (0.075 + 0.025 * float(i)), -1.0));
    }
    return d;
  }
  if (id == 3) {                                          // skull
    vec2 q = vec2(abs(p.x), p.y);
    float head = length((p - vec2(0, -0.16)) * vec2(1.0, 1.06)) - 0.64;
    float jaw = box(p - vec2(0, 0.46), vec2(0.36, 0.28), 0.1);
    float d = min(head, jaw);
    d = max(d, -(length((q - vec2(0.27, -0.04)) * vec2(1.0, 0.95)) - 0.19));
    d = max(d, -tri(p, vec2(0, 0.14), vec2(-0.1, 0.34), vec2(0.1, 0.34)));
    d = max(d, -box(q - vec2(0.0, 0.66), vec2(0.028, 0.14), 0.02));
    d = max(d, -box(q - vec2(0.19, 0.66), vec2(0.028, 0.14), 0.02));
    return d;
  }
  if (id == 4) return fang(p);
  if (id == 5 || id == 6) {                               // one step to the left, to the right
    vec2 q = vec2(id == 5 ? -p.x : p.x, abs(p.y));
    return seg(q, vec2(0.34, 0.0), vec2(-0.30, 0.64)) - 0.10;
  }
  if (id == 7) return min(seg(p, vec2(-0.62, 0.06), vec2(-0.16, 0.50)), seg(p, vec2(-0.16, 0.50), vec2(0.66, -0.50))) - 0.11;   // tick
  if (id >= 8 && id <= 10) {                              // the mouse, with the part to use filled in
    float body = box(p, vec2(0.56, 0.86), 0.54), line = abs(body) - 0.07;
    line = min(line, max(abs(p.y + 0.12) - 0.06, body));
    if (id == 10) return min(line, box(p - vec2(0, -0.46), vec2(0.13, 0.24), 0.12));
    line = min(line, max(max(abs(p.x) - 0.06, p.y + 0.12), body));
    float side = id == 8 ? p.x : -p.x;
    return min(line, max(max(body, p.y + 0.12), side));
  }
  if (id == 11) {                                         // die, for a fighter picked at random
    float d = abs(box(p, vec2(0.74), 0.20)) - 0.07;
    d = min(d, length(p) - 0.13);
    d = min(d, length(abs(p) - vec2(0.38)) - 0.13);
    return d;
  }
  if (id == 12) return min(seg(vec2(p.x, abs(p.y)), vec2(0), vec2(0.56, 0.56)), seg(vec2(p.x, abs(p.y)), vec2(0), vec2(-0.56, 0.56))) - 0.10;   // cross
  if (id == 13) {                                         // drop
    vec2 q = vec2(abs(p.x), p.y);
    return min(length(p - vec2(0, 0.30)) - 0.52, tri(p, vec2(0, -0.92), vec2(0.46, 0.06), vec2(-0.46, 0.06)));
  }
  if (id == 14 || id == 15) return fang(id == 14 ? vec2(p.y, p.x) : vec2(p.y, -p.x));      // fangs that lie on their side and point right, left
  if (id == 16) return length(p) - 1.0;
  return 1e3;
}
void main() {
  U u = items[vId];
  if (u.p.w > 0.5) {
    // p.x = screen pixels per atlas-distance unit, computed on the CPU from the text size
    vec2 dx = dFdx(vUv) * 0.25, dy = dFdy(vUv) * 0.25;
    vec4 s = vec4(textureLod(uFont, vUv - dx - dy, 0.0).r, textureLod(uFont, vUv + dx - dy, 0.0).r, textureLod(uFont, vUv - dx + dy, 0.0).r, textureLod(uFont, vUv + dx + dy, 0.0).r);
    if (u.p.z > 0.5) {                                    // soft dark backing, so text reads over any scene
      float sh = saturate((dot(s, vec4(0.25)) - 0.5) * u.p.x / 3.0 + 1.0);
      oColor = vec4(0, 0, 0, sh * sh * 0.6 * u.color.a * u.p.y);
      return;
    }
    vec4 cov = clamp((s - 0.5) * u.p.x * 1.35 + 0.5, 0.0, 1.0);
    vec3 tone = u.color.rgb * (1.0 - u.q.z * saturate((vPos.y + u.rect.y - u.q.x) / max(u.q.y, 1.0)));
    oColor = vec4(tone, 1.0) * (dot(cov, vec4(0.25)) * u.color.a);
    return;
  }
  vec2 hs = u.rect.zw * 0.5, c = vPos - hs;
  float slant = u.q.x / max(u.rect.w, 1.0);               // pixels to the side for each pixel down
  c.x += slant * c.y;
  float radius = min(u.p.x, min(hs.x, hs.y)), edge = box(c, hs, radius) / sqrt(1.0 + slant * slant * step(abs(c.y) - hs.y, abs(c.x) - hs.x));
  if (u.q.y > 0.0) edge = max(edge, -edge - u.q.y);
  float a = u.q.z > 0.0 ? smoothstep(1.0, -1.0, edge / (u.q.z * 1.5)) : saturate(0.5 - edge);
  if (u.q.w > 0.5) {
    vec2 at = clamp(vec2(c.x + hs.x, vPos.y) / u.rect.zw, 0.0, 1.0);
    float t = u.q.w < 1.5 ? at.x : u.q.w < 2.5 ? 1.0 - at.x : u.q.w < 3.5 ? at.y : 1.0 - at.y;
    u.color = mix(u.color, u.color2, t);
  }
  if (u.p.z > 63.5) {
    vec4 t = picture(u.uv, vPos / u.rect.zw, u.rect.zw * 1.3);      // a little sharper than one texel for each pixel
    oColor = vec4(t.rgb * u.color.rgb, t.a) * (a * u.color.a);
    return;
  }
  if (u.p.z > 62.5) {
    oColor = vec4(textureLod(uInset, vPos / u.rect.zw, 0.0).rgb * u.color.rgb, 1.0) * (a * u.color.a);
    return;
  }
  if (u.p.z >= 0.0) {
    float s = min(hs.x, hs.y), d = icon(int(u.p.z + 0.5), c / s) * s;
    a = u.q.z > 0.0 ? smoothstep(1.0, -1.0, d / (u.q.z * 1.5)) : saturate(0.5 - d);
  }
  if (u.p.y >= 0.0) {
    float turn = fract(atan(c.x, -c.y) / (2.0 * PI) + 1.0);  // clockwise from twelve o'clock
    float w = saturate(u.p.y), px = max(length(c), 0.5) * 2.0 * PI;
    float cut = w >= 1.0 ? 1.0 : w <= 0.0 ? 0.0 : saturate((w - turn) * px + 0.5) * saturate(turn * px + 0.5);
    a *= cut;
  }
  if (a <= 0.0) discard;
  oColor = vec4(u.color.rgb, 1.0) * (u.color.a * a);
}
