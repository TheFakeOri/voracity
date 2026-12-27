#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
// The arena as a flat page, for the one fighter who sees it that way: what is north is up, walls are cut open and full of masonry,
// and behind the open space stand the bays of a ruin that never ends. The camera looks straight down from very far away.
layout(set = 0, binding = 21) uniform sampler2D uWalls;      // r tall, g low: metres to the nearest wall, 0.5 = its face
layout(set = 0, binding = 22) uniform sampler2D uBays;       // four bays of 8 m, a = stone
layout(set = 0, binding = 23) uniform sampler2D uRubble;     // 6 m of a wall from the inside
layout(constant_id = 1) const uint LEVEL = 2u;               // as in forward.frag
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 oColor;
const vec3 SKY = vec3(0.235, 0.330, 0.365), DEEP = vec3(0.030, 0.050, 0.064), LAMP = vec3(0.95, 0.60, 0.30);

vec2 walls(vec2 p) { return (textureLod(uWalls, p * F.page.yz + 0.5, 0.0).rg * 2.0 - 1.0) * F.page.w; }
float hash21(vec2 p) { return hash31(vec3(p, 7.31)); }
float fbm(vec3 p) { return valueNoise(p) * 0.55 + valueNoise(p * 2.13 + 3.1) * 0.29 + valueNoise(p * 4.4 + 8.7) * 0.16; }

// One storey after another, as far as one looks. q in metres with y up; near: how sharp and how dark.
vec4 bays(vec2 q, float metresPerPixel, float seed) {
  vec2 cell = floor(q / 8.0), at = q / 8.0 - cell;
  float pick = hash21(cell + seed), gone = hash21(cell * 1.7 + seed + 31.0);
  if (hash21(cell + seed + 77.0) < 0.5) at.x = 1.0 - at.x;
  float n = gone < 0.15 ? 0.0 : floor(pick * 3.999), stands = 1.0;
  if (gone < 0.15) {                                          // fallen down but for its pillars
    float bite = 0.05 * valueNoise(vec3(q * 2.3, seed)) + 0.02 * valueNoise(vec3(q * 7.0, seed));
    stands = max(step(0.5 - abs(at.x - 0.5), 0.085 + bite), step(0.5 - abs(at.y - 0.5), 0.022 + 0.6 * bite * step(0.5, at.y)));
  }
  float texel = 1.0 / float(textureSize(uBays, 0).x), lod = clamp(log2(metresPerPixel / 16.0 / texel), 0.0, 6.0);
  vec2 inset = vec2(0.5 * exp2(ceil(lod)) * texel);
  vec2 uv = clamp(vec2(at.x, 1.0 - at.y) * 0.5, inset, 0.5 - inset) + vec2(mod(n, 2.0), floor(n * 0.5)) * 0.5;
  vec4 c = textureLod(uBays, uv, lod);
  return vec4(c.rgb, stands * smoothstep(0.10, 0.90, c.a));            // compressing leaves a trace of it in the openings
}
// What stops a body but no shot is ironwork: a frame, and bars crossing in it. x how much of it is iron, y how much light it catches.
vec2 lattice(vec2 p, float in_, float aa) {
  vec2 r = vec2(p.x + p.y, p.x - p.y) * 0.7071 / 0.62, cell = abs(fract(r) - 0.5) * 0.62, knot = (fract(r + 0.5) - 0.5) * 0.62;
  float bars = 0.31 - max(cell.x, cell.y), from = length(knot), ring = abs(from - 0.135) - 0.022;
  float far = min(min(bars - 0.032, ring), min(from - 0.062, abs(in_ - 0.075) - 0.075));
  return vec2(smoothstep(aa, -aa, far), saturate(-far / 0.022));
}
void main() {
  vec3 far_ = worldFromDepth(vUv, 1.0), ray = far_ - F.eyeTime.xyz;
  vec2 p = F.eyeTime.xz + ray.xz * (-F.eyeTime.y / ray.y), eye = F.eyeTime.xz;
  float t = F.eyeTime.w, px = length(vec2(dFdx(p.x), dFdy(p.y))) * 0.7071 + 1e-5;
  vec2 up = vec2(p.x, -p.y), at = vec2(eye.x, -eye.y);
  float wide = smoothstep(0.02, 0.06, px);                    // the whole arena at once: a plan more than a picture

  // Behind everything: a pale evening, brighter where the ruin opens.
  vec2 q = up * 0.30 + at * 0.08;
  float cloud = fbm(vec3(q * vec2(0.22, 0.5) + vec2(t * 0.012, 0.0), t * 0.01));
  vec3 c = SKY * (0.40 + 0.62 * cloud) + vec3(0.20, 0.135, 0.068) * pow(saturate(cloud * 1.5 - 0.42), 2.0);
  // Three rows of bays, one behind the other; what is farther away drowns in the air between them and moves less.
  float shaft = 0.0;
  if (LEVEL > 0u) shaft = smoothstep(0.50, 0.82, valueNoise(vec3((up.x + up.y * 0.62) * 0.20 + at.x * -0.08, t * 0.03, 2.0))) * smoothstep(0.35, 0.65, valueNoise(vec3((up.x + up.y * 0.62) * 0.9, t * 0.05, 9.0)) + 0.18);
  for (int i = LEVEL > 0u ? 0 : 1; i < 3; ++i) {
    float s = i == 0 ? 2.1 : i == 1 ? 1.45 : 1.0, follow = i == 0 ? 0.72 : i == 1 ? 0.50 : 0.24;
    vec2 b = (up - at * follow) * s + vec2(float(i) * 3.7 + 1.3, float(i) * 2.9);
    vec4 stone = bays(b, px * s, float(i) * 13.0);
    float depth_ = i == 0 ? 0.80 : i == 1 ? 0.58 : 0.30;
    vec3 lit = stone.rgb * (i == 2 ? vec3(0.17, 0.20, 0.21) : vec3(0.24, 0.28, 0.30));
    vec3 air = mix(SKY * 0.42, DEEP, i == 2 ? 0.62 : 0.30) * (0.72 + 0.6 * cloud);
    c = mix(c, mix(lit, air, depth_), stone.a * (1.0 - 0.6 * wide));
    c = mix(c, air, (i == 2 ? 0.22 : 0.30) * (0.5 + 0.5 * fbm(vec3(up * 0.16 + float(i) * 5.0 + vec2(t * 0.03, 0.0), t * 0.02))));
    c += vec3(0.070, 0.080, 0.068) * shaft * (i == 2 ? 0.30 : 0.45);
  }
  c = mix(c, SKY * 0.34, wide * 0.85);

  // The walls, cut open. Their faces crumble by a hand's breadth at most, so what one sees is what one flies into.
  vec2 d = walls(p);
  float crumble = (fbm(vec3(p * 2.6, 4.0)) - 0.5) * 0.17 + (valueNoise(vec3(p * 11.0, 1.0)) - 0.5) * 0.045;
  const float e = 0.09;
  for (int k = 0; k < 2; ++k) {                               // low ones first: a tall one stands before them
    float w = k == 0 ? d.y : d.x;
    c *= 1.0 - (k == 0 ? 0.34 : 0.50) * (1.0 - smoothstep(0.0, k == 0 ? 0.6 : 1.1, w));          // they shade what is behind them
    if (w > 0.45) continue;
    vec2 n = vec2(walls(p + vec2(e, 0)).x - walls(p - vec2(e, 0)).x, walls(p + vec2(0, e)).x - walls(p - vec2(0, e)).x);
    if (k == 0) {
      vec2 iron = lattice(up, -w, max(px * 0.8, 0.004));
      if (w > 0.0) continue;
      float rust = fbm(vec3(p * 3.7, 11.0));
      vec3 m = mix(vec3(0.036, 0.040, 0.044), vec3(0.062, 0.034, 0.020), smoothstep(0.45, 0.70, rust)) * (0.35 + 1.9 * iron.y);
      c = mix(c * 0.84, m, iron.x * (1.0 - 0.55 * wide));
      continue;
    }
    float len = length(n); n = len > 1e-4 ? n / len : vec2(0, -1);
    float top = smoothstep(0.45, 0.85, -n.y);                                                     // the side that faces up
    float grass = top * (1.0 - wide);
    float blade = grass * (0.02 + 0.19 * pow(valueNoise(vec3(p.x * 17.0 + 0.25 * sin(t * 1.3 + p.x * 0.8) * saturate(w * 6.0), floor(p.y * 0.4), 3.0)), 1.6) + 0.08 * valueNoise(vec3(p.x * 2.1, 0.0, 6.0)));
    float s = w + crumble * (1.0 - wide), aa = max(px * 0.8, 1e-4);
    float leaf = smoothstep(aa, -aa, w - blade) * grass, body = smoothstep(aa, -aa, s);
    vec3 green = pow(textureLod(uMoss, p * 0.6, 1.0).rgb, vec3(1.0)) * vec3(0.52, 0.60, 0.40);
    if (leaf > 0.0) c = mix(c, green * (0.35 + 1.5 * saturate(w * 5.0 + 0.15)), leaf);
    if (body > 0.0) {
      float in_ = max(-s, 0.0);
      vec3 stone = textureLod(uRubble, p / 6.0, clamp(log2(px * 1024.0 / 6.0), 0.0, 8.0)).rgb;
      float round_ = 1.0 - smoothstep(0.0, 0.30, in_);                                            // the edge is worn round and catches the light
      float light = mix(0.42, 0.42 + 0.85 * saturate(dot(n, normalize(vec2(-0.35, -1.0)))) - 0.26 * saturate(n.y), round_);
      light *= mix(1.0, 0.17, smoothstep(0.25, 1.7, in_));         // and the inside is dark
      vec3 m = stone * light * vec3(0.92, 0.95, 1.0);
      float mossy = grass * smoothstep(0.34, 0.0, in_ - 0.22 * fbm(vec3(p * 3.1, 2.0)));
      m = mix(m, green * (0.55 + 0.8 * round_), mossy);
      m *= 0.25 + 0.75 * smoothstep(0.0, 0.055, in_);                                             // drawn with a dark line
      m = mix(m, vec3(0.018, 0.024, 0.029), wide * 0.75);
      c = mix(c, m, body);
    }
  }
  // Fires and spells light the stone around them.
  vec3 glow = vec3(0);
  for (int i = 0; i < int(F.envInfo.y); ++i) {
    vec3 to = F.lights[i].posRadius.xyz - vec3(p.x, F.lights[i].posRadius.y - 1.2, p.y);
    float rr = F.lights[i].posRadius.w * F.lights[i].posRadius.w, d2 = dot(to, to);
    if (d2 < rr) { float w = 1.0 - d2 / rr; glow += F.lights[i].color.rgb * w * w / (d2 + 0.6); }
  }
  c += (c * 2.4 + 0.004) * glow;

  // What a tall wall hides from the player.
  float rim, hidden = hiddenFromPlayer(vec3(p.x, 0.0, p.y), 1.0, F.sight.xy, rim) * smoothstep(-0.05, 0.25, d.x);
  c = mix(c, vec3(luma(c)) * vec3(0.17, 0.20, 0.235) + vec3(0.004, 0.005, 0.0065), hidden) + vec3(0.030, 0.040, 0.050) * rim;
  oColor = vec4(c, 1.0);
}
