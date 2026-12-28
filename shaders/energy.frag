#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
struct E { vec4 posKind; vec4 shape; vec4 color; vec4 core; vec4 beyond; vec4 more; mat4 through; };
layout(set = 0, binding = 20, std430) readonly buffer Energies { E all_[]; };
layout(set = 1, binding = 0) uniform sampler2D uThere;       // what is seen at the other end, before the light is graded
layout(constant_id = 1) const uint LEVEL = 2u;
layout(location = 0) in vec2 vQ;
layout(location = 1) in vec3 vWorld;
layout(location = 2) in vec3 vThrough;
layout(location = 3) flat in int vAt;
layout(location = 4) flat in float vLost;
layout(location = 0) out vec4 oColor;

float cloudy(vec3 p) { return valueNoise(p) * 0.55 + valueNoise(p * 2.13 + 7.1) * 0.29 + valueNoise(p * 4.41 + 3.3) * 0.16; }
vec2 turned(vec2 v, float a) { float s = sin(a), c = cos(a); return vec2(v.x * c - v.y * s, v.x * s + v.y * c); }

// The way in: another place behind a burning rim. With nowhere to lead it is a whirl that falls into itself.
vec4 doorway(E e, float behind) {
  float t = F.eyeTime.w, seed = e.core.w, r = length(vQ);
  vec2 dir = vQ / max(r, 1e-4);
  float licks = cloudy(vec3(turned(dir, t * 0.55) * 2.6, r * 2.2 - t * 1.6 + seed)), back = cloudy(vec3(turned(dir, -t * 0.9) * 4.3, r * 1.1 + t * 0.7 + seed));
  float rr = r + (licks - 0.5) * 0.10;
  float in_ = smoothstep(1.005, 0.965, rr);
  vec3 col = vec3(0);
  if (in_ > 0.0) {
    // The whirl
    float deep = log(r + 0.035), arms = 0.5 + 0.5 * sin(atan(vQ.y, vQ.x) * 3.0 + deep * 5.2 + t * 3.4 + licks * 2.2);
    float n = cloudy(vec3(turned(vQ, deep * 2.4 + t * 1.3) * 3.0, t * 0.35 + seed));
    vec3 whirl = mix(e.color.rgb * 0.05, e.color.rgb * 0.85, pow(arms * n * 1.55, 2.0)) + e.core.rgb * pow(saturate(n * 1.35 - 0.35) * arms, 4.0) * 1.6;
    whirl += e.core.rgb * exp(-r * r * 26.0) * (0.7 + 0.3 * sin(t * 6.0 + seed));
    col = whirl;
    if (e.more.y > 0.5) {
      float near_ = r * r * r;
      vec2 at = vThrough.xy / vThrough.z * e.beyond.w;
      vec2 off = turned(vQ, near_ * near_ * 0.55 * (0.7 + 0.6 * licks)) - vQ;
      at += off * vec2(0.55, -0.55) + dir * vec2(1, -1) * 0.012 * sin(r * 26.0 - t * 5.0) * (0.25 + near_);
      vec2 uv = clamp(at * 0.5 + 0.5, vec2(0.004), vec2(0.996));
      vec3 there = textureLod(uThere, uv, 0.0).rgb;
      if (LEVEL > 0u) { float split = 0.006 * near_; there.r = textureLod(uThere, uv + dir * vec2(split, -split), 0.0).r; there.b = textureLod(uThere, uv - dir * vec2(split, -split), 0.0).b; }
      there = there * mix(vec3(1.08), e.color.rgb * 1.3 + 0.25, smoothstep(0.50, 1.0, r) * 0.65);
      there += e.color.rgb * (0.030 + 0.09 * pow(back, 3.0)) + whirl * smoothstep(0.62, 1.0, r) * 0.55;
      col = mix(whirl, there, smoothstep(0.0, 1.0, e.more.x));
    }
    col *= in_;
  }
  // The rim: a white hot thread, a glow around it, and light that licks outwards
  float d = rr - 1.0, streak = 0.55 + 0.9 * back;
  float thread = exp(-d * d / 0.0011) * streak, halo = exp(-abs(d) / 0.075) * (0.35 + 0.65 * licks);
  float run = pow(0.5 + 0.5 * sin(atan(vQ.y, vQ.x) * 2.0 - t * 2.6 + seed), 6.0);
  vec3 light = mix(e.color.rgb, e.core.rgb, 0.65) * thread * (2.0 + 2.6 * run) + e.color.rgb * halo * 1.25;
  float out_ = max(d, 0.0), wisps = pow(saturate(cloudy(vec3(turned(dir, t * 0.25 + out_ * 2.4) * 3.7, out_ * 5.0 - t * 1.9 + seed)) * 1.7 - 0.45), 2.0);
  light += e.color.rgb * wisps * exp(-out_ * 6.5) * smoothstep(-0.02, 0.05, d) * 2.4 * smoothstep(0.5, 0.3, out_);
  light *= smoothstep(1.5, 1.32, max(r, 0.0));
  float here = saturate(behind / 0.12 + 0.35);
  float a = max(in_, 0.6 * exp(-d * d / 0.003));
  return vec4(col + light, a) * here;
}

// Poisoned air: a low bank of vapour. It is dense along the edge, where the danger begins, and thin in the middle, so that whoever stands in it is seen.
const float kDanger = 1.0 / 1.34;   // of the radius of the heap, see Props::emit
vec4 vapour(E e, vec3 eye, vec3 ray, float stop) {
  float R = e.shape.x, H = e.shape.y, t = F.eyeTime.w, seed = e.core.w;
  vec3 c = e.posKind.xyz, squash = vec3(1.0 / R, 1.0 / H, 1.0 / R), o = (eye - c) * squash, d = ray * squash;
  float A = dot(d, d), B = dot(o, d), D = B * B - A * (dot(o, o) - 1.0);
  if (D <= 0.0) return vec4(0);
  float s = sqrt(D), from = max((-B - s) / A, 0.0), to = min((-B + s) / A, stop);
  if (to <= from) return vec4(0);
  int steps = LEVEL == 0u ? 5 : LEVEL == 1u ? 8 : 12;
  float grain = fract(52.9829189 * fract(dot(floor(gl_FragCoord.xy), vec2(0.06711056, 0.00583715)))), len = (to - from) / float(steps), left = 1.0;
  vec3 sum = vec3(0);
  float fill = e.shape.w;
  for (int i = 0; i < steps; ++i) {
    vec3 p = eye + ray * (from + (float(i) + grain) * len), l = (p - c) * squash;
    float far = dot(l, l);
    vec3 q = p * 1.15 + vec3(seed, -t * 0.32, seed * 0.7);
    q.xz = turned(p.xz - c.xz, 0.35 * t * (1.0 - 0.6 * sqrt(far)) + seed) * 1.15 + seed;
    if (LEVEL > 0u) q += 0.55 * vec3(valueNoise(q * 0.9 + 11.0), valueNoise(q * 0.9 + 23.0), valueNoise(q * 0.9 + 37.0));       // so that it curls
    float n = LEVEL == 0u ? valueNoise(q * 1.4) : cloudy(q * 2.1);
    float body = saturate((n * 2.1 - 0.52 - far * 0.55) * 1.9) * smoothstep(1.0, 0.45, far) * smoothstep(-1.0, -0.2, l.y) * fill;
    float out_ = length(l.xz) / kDanger;
    body *= mix(0.05, 1.25, smoothstep(0.64, 0.96, out_)) * (1.0 - smoothstep(1.0, 1.16, out_));
    if (body <= 0.0) continue;
    float gone = 1.0 - exp(-body * len * 4.2);
    float hot = smoothstep(0.55, 1.0, out_) * smoothstep(0.42, 0.72, n), vein = pow(saturate(1.0 - abs(n - 0.56) * 11.0), 3.0);
    vec3 lit = e.color.rgb * (0.06 + 0.80 * pow(saturate(l.y * 0.6 + 0.45), 1.5)) * (0.25 + 1.2 * n * n * 1.6) + e.core.rgb * (hot * hot * 0.34 + vein * 0.42 * smoothstep(0.3, 0.9, out_) * (0.65 + 0.35 * sin(t * 3.0 + n * 20.0 + seed)));
    sum += left * gone * lit;
    left *= 1.0 - gone;
  }
  return vec4(sum, (1.0 - left) * 0.88);
}

// A ball of light with a skin that boils. `more.x` = it has gone through a doorway and carries that with it.
vec4 orb(E e, float behind) {
  float t = F.eyeTime.w, seed = e.core.w, r = length(vQ), wild = e.more.x;
  vec2 dir = vQ / max(r, 1e-4);
  vec3 col = vec3(0);
  float cover = 0.0;
  if (r < 1.0) {
    vec3 n = vec3(vQ, sqrt(1.0 - r * r));
    vec3 p = n;
    p.xz = turned(p.xz, t * (1.3 + wild * 1.6) + seed);
    p.xy = turned(p.xy, 0.5);
    float boil = cloudy(p * 2.3 + vec3(0, 0, t * 0.8)), web = pow(saturate(1.0 - abs(cloudy(p * 3.4 - t * 0.4) - 0.5) * 9.0), 2.0);
    float rim = pow(1.0 - n.z, 2.0);
    col = e.color.rgb * (0.10 + 0.55 * boil * boil) + e.color.rgb * rim * 1.5 + e.core.rgb * (web * (1.0 + 1.2 * wild) + pow(saturate(boil * 1.5 - 0.55), 3.0) * 2.4);
    col += e.core.rgb * exp(-r * r * 12.0) * 0.8;
    cover = smoothstep(1.0, 0.93, r) * 0.92;
    col *= smoothstep(1.0, 0.95, r);
  }
  float out_ = max(r - 0.97, 0.0);
  float flare = cloudy(vec3(turned(dir, t * 0.8 + out_) * 3.0, out_ * 2.6 - t * 1.7 + seed));
  vec3 light = e.color.rgb * exp(-out_ * 4.2) * (0.25 + 1.5 * flare * flare) * smoothstep(0.90, 1.0, r);
  for (int i = 0; i < (wild > 0.0 ? 3 : 1); ++i) {           // rings that turn about it
    float a = seed + float(i) * 2.1 + t * (1.4 + 0.5 * float(i)), flat_ = 0.20 + 0.16 * sin(t * 0.7 + float(i) * 1.9);
    vec2 q = turned(vQ, a * 0.35 + float(i) * 1.05) / vec2(1.42 + 0.16 * float(i), (1.42 + 0.16 * float(i)) * flat_);
    float ring = abs(length(q) - 1.0) * flat_, front = q.y > 0.0 && r < 0.98 ? 0.0 : 1.0;
    float spark = 0.35 + 0.65 * pow(0.5 + 0.5 * sin(atan(q.y, q.x) - a * 2.3), 3.0);
    light += mix(e.color.rgb, e.core.rgb, 0.6 + 0.4 * wild) * exp(-ring * ring / 0.0009) * spark * front * (0.9 + 0.35 * wild);
  }
  light *= smoothstep(2.2, 1.7, r);
  float here = saturate(behind / 0.3 + 0.6);
  return vec4(col + light, cover) * here;
}

// A window into another time: the same place as it was. The frame is a clock without hands, and its strokes go out one after the other as time runs out.
vec4 window(E e, float behind) {
  float t = F.eyeTime.w, seed = e.core.w, left = e.more.x;
  vec2 size = max(e.shape.xy, vec2(0.1)), p = vQ * size, q = abs(p) - size + 0.22;
  float d = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - 0.22;            // metres from its edge, less than 0 = inside
  float mist = cloudy(vec3(p * 1.5, t * 0.22 + seed)), in_ = smoothstep(0.012, -0.012, d);
  vec3 col = vec3(0);
  if (in_ > 0.0) {
    float edge = exp(d * 4.2);
    col = mix(e.color.rgb * 0.10, e.core.rgb * 0.75, mist * mist) * 0.8;
    if (e.more.y > 0.5) {
      vec2 at = vThrough.xy / vThrough.z * e.beyond.w;
      at += (vec2(mist, cloudy(vec3(p * 1.7 + 9.0, t * 0.25))) - 0.5) * 0.030 * edge;
      vec2 uv = clamp(at * 0.5 + 0.5, vec2(0.004), vec2(0.996));
      vec3 there = textureLod(uThere, uv, 0.0).rgb;
      if (LEVEL > 0u) { float split = 0.004 * edge; there.r = textureLod(uThere, uv + vec2(split, 0), 0.0).r; there.b = textureLod(uThere, uv - vec2(split, 0), 0.0).b; }
      there = mix(vec3(luma(there)), there, 0.45) * mix(vec3(1.10), e.core.rgb, 0.45) * 1.25;       // what is over has lost most of its colour
      col = mix(there, col, 0.55 * edge * edge);
    }
    col += e.core.rgb * (0.05 + 0.30 * edge * edge * (0.6 + 0.8 * mist));
    float glint = fract(t * 0.16 + seed) * 5.0 - 2.5, across = (p.x + p.y * 0.55) - glint;
    col += e.core.rgb * exp(-across * across * 26.0) * 0.10;
    col *= in_;
  }
  // The frame: two thin lines, and sixty strokes between them
  float around = atan(vQ.x, -vQ.y) / 6.2831853 + 0.5;
  float stroke = abs(fract(around * 60.0 + 0.5) - 0.5), hour = step(0.4, abs(fract(around * 12.0) - 0.5));
  float on = step(around, left), pulse = left < 0.2 ? 0.65 + 0.35 * sin(t * 15.0) : 1.0;
  float inner = exp(-pow(d / 0.012, 2.0)), outer = exp(-pow((d - 0.13) / 0.009, 2.0)), band = smoothstep(0.0, 0.015, d) * smoothstep(0.13, 0.115, d);
  float marks = band * smoothstep(mix(0.10, 0.20, hour), 0.05, stroke) * mix(smoothstep(0.04, 0.055, d), 1.0, hour);
  vec3 light = e.core.rgb * (inner * 2.4 + outer * 1.3 * mix(0.35, 1.0, on)) * pulse + mix(e.color.rgb * 0.10, mix(e.color.rgb, e.core.rgb, 0.4) * 2.6, on) * marks * pulse;
  float out_ = max(d - 0.13, 0.0);
  light += e.color.rgb * exp(-out_ * 9.0) * step(0.0, d) * (0.16 + 0.30 * mist) * smoothstep(0.45, 0.25, out_);
  float a = max(max(in_, band * 0.72), 0.6 * max(inner, outer));
  return vec4(col + light, a) * saturate(behind / 0.12 + 0.35);
}

// A shell in which time stands still: clear, with the lines of a dial on it, and nothing on it moves.
vec4 dome(E e, vec3 eye, vec3 ray, float stop) {
  float R = e.shape.x, H = e.shape.y, seed = e.core.w, left = e.more.x;
  vec3 squash = vec3(1.0 / R, 1.0 / H, 1.0 / R), o = (eye - e.posKind.xyz) * squash, d = ray * squash;
  float A = dot(d, d), B = dot(o, d), D = B * B - A * (dot(o, o) - 1.0);
  if (D <= 0.0) return vec4(0);
  vec3 sum = vec3(0);
  float cover = 0.0;
  for (int side = 0; side < 2; ++side) {
    float at = (-B + (side == 0 ? -1.0 : 1.0) * sqrt(D)) / A;
    if (at <= 0.0 || at > stop) continue;
    vec3 n = o + d * at;
    if (n.y < 0.0) continue;
    float rim = pow(1.0 - abs(dot(normalize(n * squash), ray)), 2.6);
    float turn = atan(n.x, n.z) / 6.2831853 + 0.5, high = asin(saturate(n.y)) / 1.5707963;
    float wide = R * sqrt(max(1.0 - n.y * n.y, 0.0)) * 6.2831853;            // metres around at this height
    float hour = abs(fract(turn * 12.0 + 0.5) - 0.5) / 12.0 * wide, minute = abs(fract(turn * 60.0 + 0.5) - 0.5) / 60.0 * wide;
    float lines = exp(-pow(hour / 0.020, 2.0)) * smoothstep(0.62, 0.02, high) + exp(-pow(minute / 0.013, 2.0)) * smoothstep(0.075, 0.055, high);
    float rings = exp(-pow((high - 0.085) * R * 1.5 / 0.016, 2.0)) + 0.6 * exp(-pow((high - 0.62) * R * 1.5 / 0.016, 2.0));
    float flaw = valueNoise(n * 5.0 + seed), crack = pow(saturate(1.0 - abs(valueNoise(n * 3.1 + seed * 2.0) - 0.5) * 22.0), 2.0);
    float front = side == 0 ? 1.0 : 0.5;
    sum += front * (e.color.rgb * rim * (0.35 + 0.35 * flaw) + e.core.rgb * ((lines + rings) * 0.42 * mix(0.35, 1.0, step(turn, left)) + crack * rim * 0.30 + 0.012));
    cover += front * (0.10 * rim + 0.02);
  }
  return vec4(sum, saturate(cover));
}

void main() {
  E e = all_[vAt];
  float scene = viewDepth(textureLod(uDepth, gl_FragCoord.xy * F.screen.zw, 0.0).r);
  float here = -(F.view * vec4(vWorld, 1.0)).z;
  vec4 c;
  if (e.posKind.w < 0.5) { if (length(vQ) > 1.5) discard; c = doorway(e, scene - here); }
  else if (e.posKind.w < 1.5) { vec3 ray = vWorld - F.eyeTime.xyz; float len = length(ray); c = vapour(e, F.eyeTime.xyz, ray / len, scene * len / max(here, 1e-3)); }
  else if (e.posKind.w < 2.5) c = orb(e, scene - here);
  else if (e.posKind.w < 3.5) c = window(e, scene - here);
  else { vec3 ray = vWorld - F.eyeTime.xyz; float len = length(ray); c = dome(e, F.eyeTime.xyz, ray / len, scene * len / max(here, 1e-3)); }
  if (c.a <= 0.0 && luma(c.rgb) <= 0.0) discard;
  float a = e.color.a;
  if (e.posKind.w > 0.5) c.rgb *= 1.0 - vLost; else c.rgb *= 1.0 - 0.5 * vLost;
  oColor = c * a;
}
