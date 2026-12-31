#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
// Telegraphs painted onto whatever ground the depth buffer holds near y = 0. Characters are drawn after this pass and cover it.
struct D { vec4 posDir; vec4 size; vec4 color; vec4 bounds; vec4 uv; uvec4 shape; };
layout(set = 0, binding = 9, std430) readonly buffer Decals { D decals[]; };
layout(location = 0) flat in uint vId;
layout(location = 0) out vec4 oColor;
const float TOP = 0.22;
vec3 planeHit(vec2 uv) {
  vec3 d = worldFromDepth(uv, 1.0) - F.eyeTime.xyz;
  return F.eyeTime.xyz + d * (-F.eyeTime.y / min(d.y, -1e-4));
}
float sdBox(vec2 p, vec2 b) { vec2 d = abs(p) - b; return length(max(d, vec2(0))) + min(max(d.x, d.y), 0.0); }
float sdTri(vec2 p, vec2 a, vec2 b, vec2 c) {
  vec2 e0 = b - a, e1 = c - b, e2 = a - c, v0 = p - a, v1 = p - b, v2 = p - c;
  vec2 q0 = v0 - e0 * saturate(dot(v0, e0) / dot(e0, e0)), q1 = v1 - e1 * saturate(dot(v1, e1) / dot(e1, e1)), q2 = v2 - e2 * saturate(dot(v2, e2) / dot(e2, e2));
  float s = sign(e0.x * e2.y - e0.y * e2.x);
  vec2 d = min(min(vec2(dot(q0, q0), s * (v0.x * e0.y - v0.y * e0.x)), vec2(dot(q1, q1), s * (v1.x * e1.y - v1.y * e1.x))), vec2(dot(q2, q2), s * (v2.x * e2.y - v2.y * e2.x)));
  return -sqrt(d.x) * sign(d.y);
}
void main() {
  D d = decals[vId];
  vec2 uv = gl_FragCoord.xy * F.screen.zw;
  float z = textureLod(uDepth, uv, 0.0).r;
  vec3 flatP = planeHit(uv);
  vec3 p = z >= 1.0 ? flatP : worldFromDepth(uv, z);
  if (p.y > TOP) {
    // A silhouette pixel may still show ground in some of its samples; those are kept, the object overdraws or hides the rest.
    float far = z;
    far = max(far, textureLod(uDepth, uv + vec2(F.screen.z, 0), 0.0).r);
    far = max(far, textureLod(uDepth, uv - vec2(F.screen.z, 0), 0.0).r);
    far = max(far, textureLod(uDepth, uv + vec2(0, F.screen.w), 0.0).r);
    far = max(far, textureLod(uDepth, uv - vec2(0, F.screen.w), 0.0).r);
    p = worldFromDepth(uv, far);
    if (p.y > TOP) discard;
  }
  if (p.y < -0.6) discard;
  float height = 1.0 - smoothstep(TOP * 0.6, TOP, p.y);
  vec2 rel = p.xz - d.posDir.xy, fwd = d.posDir.zw;
  vec2 l = vec2(dot(rel, vec2(fwd.y, -fwd.x)), dot(rel, fwd));
  // Derivatives come from the flat plane: the depth buffer jumps at silhouettes.
  float aa = max(length(fwidth(flatP.xz)) * 0.7, 1e-4);
  if (d.shape.x == SHAPE_PICTURE) {
    vec2 at = l / max(d.size.x, 1e-3) * vec2(0.5, -0.5) + 0.5;
    if (any(lessThan(at, vec2(0))) || any(greaterThan(at, vec2(1)))) discard;
    vec4 t = picture(d.uv, at, vec2(2.0 * d.size.x / aa));
    float rim, seen = 1.0 - 0.8 * hiddenFromPlayer(vec3(p.x, 0.0, p.z), 1.0, F.sight.xy, rim);
    vec3 c = pow(t.rgb / max(t.a, 1e-3), vec3(2.2)) * d.color.rgb;      // the picture is stored as it looks on a screen
    float a = t.a * d.color.a * height * seen;
    oColor = vec4(c * a, a);
    return;
  }
  float r = length(l), sd, sweep, edgeW = 0.055, fillSoft;
  uint shape = d.shape.x;
  float fill = saturate(d.size.z);
  if (shape == SHAPE_RING) {
    float th = max(d.size.y, 0.02);
    sd = abs(r - (d.size.x - th * 0.5)) - th * 0.5;
    float ang = atan(l.x, l.y) / (2.0 * PI);                       // clockwise from the facing direction
    float turn = fract(ang + 1.0);
    float cut = fill >= 1.0 ? 1.0 : fill <= 0.0 ? 0.0 : saturate((fill - turn) * 2.0 * PI * r / aa + 0.5);
    float body = saturate(0.5 - sd / aa) * mix(0.22, 1.0, cut) * d.color.a * height;
    float shade = exp(-max(sd, 0.0) * 16.0) * 0.22 * d.color.a * height;     // a dark edge keeps the line readable on bright stone
    oColor = vec4(d.color.rgb * body, max(body * 0.9, shade));
    return;
  } else if (shape == SHAPE_ARC) {                                 // a note on its way to the fighter who plays it
    float part = abs(atan(l.x, l.y)) / max(fill * PI, 1e-3);
    float half_ = max(d.size.y, 0.02) * 0.5 * sqrt(saturate(1.0 - part * part * part));
    float off = abs(r - d.size.x), ends = saturate((1.0 - part) * fill * PI * r / aa);
    float body = saturate(0.5 - (off - half_) / aa) * ends, core = exp(-off * off / max(half_ * half_ * 0.18, 1e-6));
    float shade = exp(-max(off - half_, 0.0) * 14.0) * 0.34 * ends;                      // the same dark edge
    float a = d.color.a * height;
    oColor = vec4((d.color.rgb * (0.60 + 0.40 * core) + vec3(0.08) * core) * body * a, max(body * 0.94, shade) * a);
    return;
  } else if (shape == SHAPE_EYE && d.size.y < 0.0) {               // the eye of somebody who lies under the ground
    vec2 q = l / max(d.size.x, 1e-3), at = q - vec2(0.0, -d.size.y);
    float soft = aa / max(d.size.x, 1e-3), lid = 0.58 * fill * pow(saturate(1.0 - q.x * q.x), 0.75), gap = abs(q.y) - lid;
    float inside = saturate(0.5 - gap / soft) * step(0.01, fill) * step(abs(q.x), 1.0), out01 = length(at) / 0.44, ring = valueNoise(vec3(normalize(at + 1e-4) * 6.0, d.posDir.x));
    vec3 c = d.color.rgb * (0.62 - 0.34 * abs(q.x)) * mix(vec3(1.0), vec3(0.72, 0.36, 0.28), smoothstep(0.60, 0.72, valueNoise(vec3(q * vec2(5.0, 13.0), d.posDir.x * 7.0))) * 0.6);
    c = mix(c, mix(vec3(0.30, 0.21, 0.055), vec3(0.075, 0.045, 0.014), smoothstep(0.35, 0.95, out01) + 0.35 * ring - 0.15), saturate(0.5 - (out01 - 1.0) * 0.44 / soft));
    c *= smoothstep(0.34, 0.42, out01) * (0.35 + 0.65 * smoothstep(0.0, 0.28, -gap));
    float shade = exp(-max(max(gap, 0.0), abs(q.x) - 1.0) * 4.0) * 0.70 * smoothstep(0.0, 0.2, fill) * smoothstep(1.5, 1.0, length(q)), a = d.color.a * height;
    oColor = vec4(c * inside * a, max(inside * 0.97, shade) * a);
    return;
  } else if (shape == SHAPE_EYE) {                                 // the eye of a fly in the ground, which looks where it is turned to
    vec2 q = l / max(d.size.x, 1e-3);
    float soft = aa / max(d.size.x, 1e-3), lid = 0.60 * fill * pow(saturate(1.0 - q.x * q.x), 0.75);
    float gap = abs(q.y) - lid, inside = saturate(0.5 - gap / soft) * step(0.01, fill) * step(abs(q.x), 1.0);
    vec2 at = q - vec2(0.0, d.size.y);
    float out01 = length(at) / 0.50, iris = saturate(0.5 - (out01 - 1.0) * 0.50 / soft);
    vec2 cell = at * 7.5, a0 = mod(cell, vec2(1.0, 1.732)) - vec2(0.5, 0.866), b0 = mod(cell - vec2(0.5, 0.866), vec2(1.0, 1.732)) - vec2(0.5, 0.866);
    vec2 g = abs(dot(a0, a0) < dot(b0, b0) ? a0 : b0);
    float facet = mix(1.0, smoothstep(0.0, 0.16, 0.5 - max(g.x, dot(g, vec2(0.5, 0.866)))), saturate(1.4 - soft * 9.0));      // six sides each, until they get too small to see
    float slit = smoothstep(0.075, 0.13, abs(at.x) + 0.10 * out01 * out01);
    vec3 hot = mix(vec3(1.0, 0.55, 0.12), d.color.rgb, smoothstep(0.05, 0.75, out01));
    vec3 c = hot * (0.45 + 0.75 * facet) * (1.15 - 0.55 * out01) * slit * iris + d.color.rgb * 0.05;
    float rim = exp(-abs(gap) * 13.0) * saturate(1.05 - abs(q.x) * 0.8) * step(abs(q.x), 1.15) * smoothstep(0.0, 0.12, fill);
    float shade = exp(-max(max(gap, 0.0), abs(q.x) - 1.0) * 4.0) * 0.42 * smoothstep(0.0, 0.2, fill) * smoothstep(1.5, 1.0, length(q));
    float a = d.color.a * height;
    oColor = vec4((c * inside + d.color.rgb * rim * 0.55) * a, max(inside * 0.96, shade) * a);
    return;
  } else if (shape == SHAPE_BEAM) {                                // a hand light: soft at the sides and brighter down the middle
    float off = abs(atan(l.x, l.y)) / max(d.size.y, 0.01), out01 = r / max(d.size.x, 1e-3);
    float a = (1.0 - smoothstep(0.35, 1.0, off)) * (0.55 + 0.45 * exp(-off * off * 7.0)) * smoothstep(0.02, 0.22, out01) * (1.0 - smoothstep(0.55, 1.0, out01));
    oColor = vec4(d.color.rgb * a * d.color.a * height, 0.0);
    return;
  } else if (shape == SHAPE_DISC) {
    sd = r - d.size.x;
    sweep = r / max(d.size.x, 1e-3);
    fillSoft = r / max(d.size.x, 1e-3);
  } else if (shape == SHAPE_CONE) {
    float h = clamp(d.size.y, 0.01, PI);
    vec2 q = vec2(abs(l.x), l.y);
    vec2 sc = vec2(sin(h), cos(h));
    float side = length(q - sc * clamp(dot(q, sc), 0.0, d.size.x));
    float inside = sc.y * q.x - sc.x * q.y;                        // < 0 within the wedge
    if (h >= PI - 0.01) sd = r - d.size.x;
    else sd = max(r - d.size.x, side * (h <= PI * 0.5 || q.y < 0.0 ? sign(inside) : -1.0));
    sweep = r / max(d.size.x, 1e-3);
    fillSoft = sweep;
  } else if (shape == SHAPE_LINE) {
    vec2 b = vec2(d.size.y, d.size.x) * 0.5;
    float rc = min(b.x, b.y) * 0.25;
    sd = sdBox(l - vec2(0.0, b.y), b - rc) - rc;
    sweep = l.y / max(d.size.x, 1e-3);
    fillSoft = saturate(l.y / max(d.size.x, 1e-3));
  } else {
    float L = d.size.x, W = d.size.y, head = min(W * 1.1, L * 0.6);
    float shaft = sdBox(l - vec2(0.0, (L - head) * 0.5), vec2(W * 0.24, (L - head) * 0.5 + 0.01));
    float tip = sdTri(l, vec2(-W * 0.5, L - head), vec2(W * 0.5, L - head), vec2(0.0, L));
    sd = min(shaft, tip);
    sweep = l.y / max(L, 1e-3);
    fillSoft = saturate(l.y / max(L, 1e-3));
  }
  float body = saturate(0.5 - sd / aa);
  float edge = saturate(0.5 + (sd + edgeW) / aa) * body;
  float extent = shape == SHAPE_CONE || shape == SHAPE_DISC || shape == SHAPE_LINE || shape == SHAPE_ARROW ? d.size.x : 1.0;
  float swept = fill >= 1.0 ? 1.0 : fill <= 0.0 ? 0.0 : saturate((fill - sweep) * extent / aa + 0.5);
  float front = fill > 0.0 && fill < 1.0 ? exp(-abs(fill - sweep) * extent * 18.0) : 0.0;
  float a = body * (0.14 + swept * (0.20 + 0.14 * fillSoft)) + edge * 0.45 + body * front * 0.25;
  a = saturate(a) * d.color.a * height;
  oColor = vec4(d.color.rgb * a, a * 0.85);
}
