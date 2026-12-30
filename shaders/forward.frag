#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "material.glsl"
layout(location = 0) in vec3 vWorld;
layout(location = 1) in vec3 vNormal;
layout(location = 2) in vec4 vTangent;
layout(location = 3) in vec4 vUv;
layout(location = 4) in vec4 vColor;
layout(location = 5) in vec3 vLocal;
layout(location = 6) flat in uint vInst;
layout(location = 0) out vec4 oColor;
// How much is worth its price: 0 on Low, 1 on Medium, 2 on High. The driver leaves out whatever a level doesn't use.
layout(constant_id = 1) const uint LEVEL = 2u;
const bool LEAN = LEVEL == 0u, RICH = LEVEL >= 2u;
// What this version of the shader is for, see Part in pipelines.cpp. Most of the picture is solid arena, which runs much quicker without all that only others need.
layout(constant_id = 2) const uint PART = 0u;
const bool ANY = PART == 0u, ARENA = PART == 1u, FIGURE = PART == 2u;   // 3 is what is cut out or falls apart in the arena
#undef KIND
#undef IN_HAND
#define KIND(r) (FIGURE ? 1u : ARENA ? 0u : ((r).misc.z & 3u))
#define IN_HAND(r) (!ARENA && ((r).misc.z & 8u) != 0u)
layout(set = 0, binding = 24) uniform sampler2D uLast;       // the lit scene of the last picture

// 7x7 tent filter built from 16 bilinear comparisons (Castano, "Shadow Mapping Summary").
float tap(vec2 base, float u, float v, float z, float inv) { return textureLod(uShadow, vec3(base + vec2(u, v) * inv, z), 0.0); }
float shadowFilter(vec3 c) {
  float size = F.envInfo.z, inv = 1.0 / size;
  vec2 uv = c.xy * size;
  vec2 base = floor(uv + 0.5);
  float s = uv.x + 0.5 - base.x, t = uv.y + 0.5 - base.y;
  base = (base - 0.5) * inv;
  float uw[4] = float[](5.0 * s - 6.0, 11.0 * s - 28.0, -(11.0 * s + 17.0), -(5.0 * s + 1.0));
  float vw[4] = float[](5.0 * t - 6.0, 11.0 * t - 28.0, -(11.0 * t + 17.0), -(5.0 * t + 1.0));
  float u[4] = float[]((4.0 * s - 5.0) / uw[0] - 3.0, (4.0 * s - 16.0) / uw[1] - 1.0, -(7.0 * s + 5.0) / uw[2] + 1.0, -s / uw[3] + 3.0);
  float v[4] = float[]((4.0 * t - 5.0) / vw[0] - 3.0, (4.0 * t - 16.0) / vw[1] - 1.0, -(7.0 * t + 5.0) / vw[2] + 1.0, -t / vw[3] + 3.0);
  if (F.detail.x < 0.5) return (tap(base, u[1], v[1], c.z, inv) + tap(base, u[2], v[1], c.z, inv) + tap(base, u[1], v[2], c.z, inv) + tap(base, u[2], v[2], c.z, inv)) * 0.25;
  // Most of the picture is all light or all shade, which the corners and the middle tell. Only where they disagree the rest is looked at too.
  bool fine = F.detail.x > 1.5;
  #define TAP(x, y) tap(base, u[x], v[y], c.z, inv)
  vec4 corner = vec4(TAP(0, 0), TAP(3, 0), TAP(0, 3), TAP(3, 3)), middle = vec4(TAP(1, 1), TAP(2, 2), 0.0, 0.0);
  if (fine) middle.zw = vec2(TAP(2, 1), TAP(1, 2));
  float some = dot(corner, vec4(1)) + dot(middle, vec4(1)), most = fine ? 8.0 : 6.0;
  if (some < 0.001) return 0.0;
  if (some > most - 0.001) return 1.0;
  if (!fine) middle.zw = vec2(TAP(2, 1), TAP(1, 2));
  float sum = dot(corner, vec4(uw[0] * vw[0], uw[3] * vw[0], uw[0] * vw[3], uw[3] * vw[3])) + dot(middle, vec4(uw[1] * vw[1], uw[2] * vw[2], uw[2] * vw[1], uw[1] * vw[2]));
  for (int k = 1; k < 3; ++k) sum += uw[k] * (vw[0] * TAP(k, 0) + vw[3] * TAP(k, 3)) + vw[k] * (uw[0] * TAP(0, k) + uw[3] * TAP(3, k));
  return sum / 2704.0;
}
vec3 sunShadow(vec3 p, vec3 n, float ndl) {
  if (F.sunColor.w < 0.5) return vec3(1.0);
  float slope = sqrt(1.0 - ndl * ndl);
  vec4 c = F.shadowMat * vec4(p + n * F.sunDir.w * (1.0 + 3.0 * slope), 1.0);
  vec2 e = abs(c.xy * 2.0 - 1.0);
  float edge = max(e.x, e.y);
  if (edge >= 1.0 || c.z >= 1.0) return vec3(1.0);
  if (LEAN) return vec3(mix(shadowFilter(c.xyz), 1.0, smoothstep(0.92, 1.0, edge)));
  vec4 pane = textureLod(uGlass, c.xy, 0.0);
  vec3 tint = pane.a > 0.0 && c.z > pane.a + 0.002 ? pane.rgb : vec3(1.0);
  return mix(shadowFilter(vec3(c.xy, c.z)) * tint, vec3(1.0), smoothstep(0.92, 1.0, edge));
}
vec3 brdf(vec3 n, vec3 v, vec3 l, vec3 diffuse, vec3 f0, float a2, float ndv, vec3 energy) {
  float ndl = dot(n, l);
  if (ndl <= 0.0) return vec3(0);
  vec3 h = normalize(v + l);
  float ndh = saturate(dot(n, h)), vdh = saturate(dot(v, h));
  float d = ndh * ndh * (a2 - 1.0) + 1.0;
  float D = a2 / (PI * d * d);
  float V = 0.5 / max(ndl * sqrt(ndv * ndv * (1.0 - a2) + a2) + ndv * sqrt(ndl * ndl * (1.0 - a2) + a2), 1e-4);
  vec3 f = f0 + (1.0 - f0) * pow(1.0 - vdh, 5.0);
  return (diffuse * (1.0 - f) / PI + f * (D * V) * energy) * ndl;
}
// Sunlight that came through leaves and broken cloud: soft moving patches.
float canopyLight(vec3 p) {
  if (F.sky.w <= 0.0) return 1.0;
  vec2 q = p.xz + F.sunDir.xz / max(F.sunDir.y, 0.2) * (7.0 - p.y);
  float t = F.eyeTime.w;
  if (!RICH) {   // the same patches out of a picture
    float open = textureLod(uRipple, q * 0.021 + t * 0.0035, 0.0).b * 0.45 + textureLod(uRipple, q * 0.083 + vec2(sin(t * 0.55), cos(t * 0.43)) * 0.012, 0.0).b * 0.55;
    return mix(1.0, mix(0.10, 1.12, smoothstep(0.40, 0.56, open)), F.sky.w);
  }
  vec2 sway = vec2(sin(t * 0.55), cos(t * 0.43)) * 0.12;
  float cloud = valueNoise(vec3(q * 0.16 + t * 0.035, t * 0.02));
  float leaves = valueNoise(vec3(q * 0.62 + sway, t * 0.06)) * 0.62 + valueNoise(vec3(q * 1.7 + sway * 2.2, 5.0 + t * 0.09)) * 0.38;
  float open = smoothstep(0.34, 0.60, leaves * 0.62 + cloud * 0.38);
  return mix(1.0, mix(0.10, 1.12, open), F.sky.w);
}
float lightShadow(vec3 light, vec3 p, uvec2 near) {
  float lit = 1.0;
  if (LEAN) return lit;
  for (int word = 0; word < 2; ++word) for (uint mask = near[word]; mask != 0u; mask &= mask - 1u) {
    int i = word * 32 + findLSB(mask);
    float at, cut = cutBy(F.occluders[i], light.xz, p.xz, 0.05, 0.10, at);
    if (cut <= 0.0) continue;
    float y = mix(light.y, p.y, at), top = F.occluders[i].more.z;
    lit *= 1.0 - cut * (1.0 - smoothstep(top - 0.35, top + 0.1, y));
  }
  return lit;
}
vec3 irradiance(vec3 n) {
  return max(F.sh[0].rgb + F.sh[1].rgb * n.y + F.sh[2].rgb * n.z + F.sh[3].rgb * n.x + F.sh[4].rgb * (n.x * n.y) + F.sh[5].rgb * (n.y * n.z)
    + F.sh[6].rgb * (3.0 * n.z * n.z - 1.0) + F.sh[7].rgb * (n.x * n.z) + F.sh[8].rgb * (n.x * n.x - n.y * n.y), vec3(0));
}
// Moss, damp and puddles on whatever lies still, from the picture of the ground. Changes the surface in place.
float settleLean(vec4 c, float willing, vec3 Ng, float shade, inout vec3 base, inout vec3 N, inout float rough, inout float metal, float occ) {
  float y = max(vWorld.y, 0.0), noise = texture(uRipple, vWorld.xz * 0.055).b;
  base *= mix(vec3(1.0), mix(vec3(0.50, 0.52, 0.56), vec3(1.06, 0.99, 0.90), smoothstep(0.28, 0.70, noise)), willing);
  float want = 1.2 * c.r * willing * (mix(0.55, 1.0, exp(-y * 0.8)) * smoothstep(0.10, 0.80, N.y) + saturate(1.0 - shade) * 0.55 * smoothstep(-0.2, 0.5, N.y));
  float moss = 0.0;
  if (want > 0.35) {
    vec3 green = texture(uMoss, vWorld.xz * 0.62 + vWorld.y * 0.35).rgb;
    moss = smoothstep(0.50, 0.72, want + (saturate(luma(green) * 7.0) - 0.5) * 0.30);
    base = mix(base, green * mix(vec3(0.62, 0.74, 0.66), vec3(1.05, 0.86, 0.50), smoothstep(0.42, 0.72, noise)) * (0.45 + 0.55 * shade), moss);
    N = normalize(mix(N, mix(Ng, vec3(0, 1, 0), 0.4), moss * 0.7));
    metal *= 1.0 - moss;
  }
  float damp = c.g * smoothstep(1.4, 0.0, y) * willing * (1.0 - moss);
  base *= 1.0 - 0.44 * damp;
  rough = mix(rough * (1.0 - 0.38 * damp), 0.92, moss);
  if (vWorld.y < F.cover.z + 0.12 && vWorld.y > -8.0) base *= mix(vec3(1), vec3(0.30, 0.40, 0.26), smoothstep(F.cover.z + 0.12, F.cover.z - 0.05, vWorld.y));
  float level = c.g + (noise - 0.5) * 0.7 - 0.35 * moss;
  float pool = smoothstep(0.69, 0.71, level) * smoothstep(0.93, 0.995, Ng.y) * smoothstep(0.10, 0.03, y) * step(-0.2, vWorld.y);
  base *= 1.0 - 0.45 * pool;
  if (pool > 0.5) N = vec3(0, 1, 0), rough = 0.07;
  return pool;
}
float settle(vec4 c, float willing, vec3 Ng, float shade, inout vec3 base, inout vec3 N, inout float rough, inout float metal, inout float occ) {   // returns how much of a mirror it became
  float y = max(vWorld.y, 0.0);
  vec3 green = texture(uMoss, vWorld.xz * 0.62 + vWorld.y * 0.35).rgb;
  float tuft = saturate(luma(green) * 7.0);
  float crevice = saturate(1.0 - min(occ, shade));
  float want = c.r * willing * mix(0.55, 1.0, exp(-y * 0.8)) * smoothstep(0.10, 0.80, N.y) + crevice * 0.55 * c.r * willing * smoothstep(-0.2, 0.5, N.y);
  float moss = smoothstep(0.50, 0.72, want + (tuft - 0.5) * 0.30);
  // Two centuries of rain: broad stains, darker where it stays wet.
  float stain = texture(uRipple, vWorld.xz * 0.031 + 0.37).b * 0.6 + texture(uRipple, (vWorld.xz + vWorld.y) * 0.13).b * 0.4;
  base *= mix(vec3(1.0), mix(vec3(0.50, 0.52, 0.56), vec3(1.06, 0.99, 0.90), smoothstep(0.28, 0.70, stain)), willing);
  if (vWorld.y < F.cover.z + 0.12 && vWorld.y > -8.0) {   // weed where the water stands
    float wash = smoothstep(F.cover.z + 0.12, F.cover.z - 0.05, vWorld.y);
    base = mix(base, base * vec3(0.30, 0.40, 0.26), wash);
    rough = mix(rough, 0.35, wash);
  }
  float damp = c.g * smoothstep(1.4, 0.0, y) * willing;
  base *= mix(1.0, 0.56, damp * (1.0 - 0.6 * moss));
  rough *= mix(1.0, 0.62, damp);
  if (moss > 0.0) {
    vec3 m = texture(uMossNormal, vWorld.xz * 0.62 + vWorld.y * 0.35).xyz * 2.0 - 1.0;
    vec3 soft = normalize(mix(Ng, vec3(0, 1, 0), 0.4) + vec3(m.x, 0.0, m.y) * 0.9);
    float old = texture(uRipple, vWorld.xz * 0.043).b;
    base = mix(base, green * mix(vec3(0.62, 0.74, 0.66), vec3(1.05, 0.86, 0.50), smoothstep(0.42, 0.72, old)) * (0.45 + 0.55 * shade), moss);
    N = normalize(mix(N, soft, moss));
    rough = mix(rough, 0.92, moss); metal *= 1.0 - moss; occ = mix(occ, 1.0, moss * 0.6);
  }
  float mirror = 0.0;
  float flat_ = smoothstep(0.93, 0.995, Ng.y) * smoothstep(0.10, 0.03, y) * step(-0.2, vWorld.y);
  if (flat_ > 0.0 && c.g > 0.2) {
    float level = c.g + (texture(uRipple, vWorld.xz * 0.055).b - 0.5) * 0.65 + (texture(uRipple, vWorld.xz * 0.4).b - 0.5) * 0.10 + crevice * 0.12 - (tuft * 0.2 + 0.2) * moss;
    float edge = max(fwidth(level), 0.004), pool = smoothstep(0.70 - edge, 0.70 + edge, level) * flat_;   // a hard edge: half wet stone would glitter
    float shore = smoothstep(0.56, 0.70, level) * flat_ * (1.0 - moss);
    base *= mix(1.0, 0.62, shore); rough = mix(rough, max(rough, 0.8), shore);
    if (pool > 0.0) {
      vec2 s = ripples(vWorld.xz * 2.0, 0.045);
      base *= mix(1.0, 0.68, pool);
      if (pool > 0.5) N = normalize(vec3(-s.x, 1.0, -s.y)), rough = 0.07;
      occ = mix(occ, 1.0, pool);
      mirror = pool;
    }
  }
  return mirror;
}
// What still water shows in the direction R: whatever of the picture lies there, or else the sky with the same haze in front of it that hangs before the real one.
// The way of the ray is followed through the depth of this picture, and the colour comes from the last one, which has it all: air, fire and fog of war.
vec3 mirrored(vec3 from, vec3 R, float blur, float open) {
  vec4 air = haze(F.eyeTime.xyz + R * min(70.0, 8.0 / max(R.y, 0.05)));      // the dust lies 8 metres deep
  vec3 sky = mix(F.fog.rgb, textureLod(uEnv, R, blur).rgb * F.sky.rgb * F.params.x, smoothstep(-0.05, 0.25, R.y)) * open;
  sky = sky * (1.0 - air.a) + air.rgb * open;
  int looks = int(F.mirror.x);
  if (LEAN || looks == 0) return sky;
  const float REACH = 9.0;
  vec4 a = F.vp[0] * vec4(from, 1.0), b = F.vp[0] * vec4(from + R * REACH, 1.0);
  if (b.w < 0.2) return sky;                        // towards the eye: nothing of that side is in the picture
  vec3 s = a.xyz / a.w, e = b.xyz / b.w;            // straight on the screen, and even in depth
  float grain = fract(52.9829189 * fract(dot(floor(gl_FragCoord.xy), vec2(0.06711056, 0.00583715))));
  float last = 0.0, at = 0.0;
  bool found = false;
  for (int i = 0; i < looks && !found; ++i) {
    at = (float(i) + 0.3 + 0.7 * grain) / float(looks);
    at *= at;                                       // close by it has to look closely
    vec3 q = mix(s, e, at);
    if (any(greaterThan(abs(q.xy), vec2(1.0)))) return sky;
    float there = viewDepth(textureLod(uDepth, q.xy * 0.5 + 0.5, 0.0).r), here = viewDepth(q.z);
    found = here > there + 0.03 && here < there + 1.2;       // not behind something far in front
    if (!found) last = at;
  }
  if (!found) return sky;
  for (int i = 0; i < 4; ++i) {
    float half_ = (last + at) * 0.5;
    vec3 q = mix(s, e, half_);
    if (viewDepth(q.z) > viewDepth(textureLod(uDepth, q.xy * 0.5 + 0.5, 0.0).r) + 0.03) at = half_; else last = half_;
  }
  vec3 q = mix(s, e, at);
  vec4 was = F.lastVp * vec4(worldFromDepth(q.xy * 0.5 + 0.5, textureLod(uDepth, q.xy * 0.5 + 0.5, 0.0).r), 1.0);
  vec2 uv = was.xy / was.w;
  float near = (1.0 - smoothstep(0.85, 1.0, max(max(abs(uv.x), abs(uv.y)), max(abs(q.x), abs(q.y))))) * (1.0 - smoothstep(0.5, 1.0, at));
  return mix(sky, min(textureLod(uLast, uv * 0.5 + 0.5, 0.0).rgb, vec3(12.0)), near);
}
// Light in and on open water. rgb is multiplied by its opacity. sun: what of it arrives here.
vec4 water(vec3 V, vec3 sun, uint lightMask, uvec2 near) {
  vec4 c = coverAt(vWorld.xz);
  bool still = vWorld.y > -0.1;      // the shallow round of the bell
  vec2 s = ripples(vWorld.xz, still ? 0.10 : 0.26);
  if (still && !LEAN) {   // drops fall from the bell and spread in rings
    for (int i = 0; i < 5; ++i) {
      float beat = F.eyeTime.w * 0.23 + float(i) * 0.37, n = floor(beat), age = fract(beat);
      vec2 o = fract(sin(vec2(n * 12.99 + float(i) * 78.23, n * 39.35 + float(i) * 11.14)) * 43758.5);
      vec2 d = vWorld.xz - vec2(cos(o.x * 6.2832), sin(o.x * 6.2832)) * mix(2.0, 3.7, o.y);
      float q = length(d), w = q - age * 2.1;
      s += d / max(q, 0.05) * sin(w * 24.0) * exp(-w * w * 26.0) * 0.26 * (1.0 - age) * (1.0 - age);
    }
  }
  vec3 N = normalize(vec3(-s.x, 1.0, -s.y));
  float behind = viewDepth(textureLod(uDepth, gl_FragCoord.xy * F.screen.zw, 0.0).r), here = viewDepth(gl_FragCoord.z);
  float along = max(behind - here, 0.0), deep = along * V.y;
  vec3 through = exp(-along * (still ? vec3(6.0, 3.9, 3.6) : vec3(2.6, 1.35, 1.25)));
  float ndv = max(dot(N, V), 1e-3), fresnel = (still ? 0.055 : 0.06) + 0.87 * pow(1.0 - ndv, 4.0);
  vec3 L = F.sunDir.xyz;
  vec3 color = (sun * vec3(0.0016, 0.0074, 0.0076) + irradiance(vec3(0, 1, 0)) * F.sky.rgb * F.params.x * vec3(0.006, 0.026, 0.030) * (still ? 3.2 : 1.6)) * (1.0 - through);
  vec3 R = reflect(-V, N);
  float open = F.cover.w > 0.5 && all(lessThan(abs(vWorld.xz * F.cover.xy), vec2(0.5))) ? c.a : 1.0;
  color += mirrored(vWorld, R, 1.0, open) * fresnel * 1.5;
  vec3 spec = brdf(N, V, L, vec3(0), vec3(0.035), 0.0016, ndv, vec3(1)) * sun;
  for (uint mask = lightMask; mask != 0u; mask &= mask - 1u) {
    Light P = F.lights[findLSB(mask)];
    vec3 d = P.posRadius.xyz - vWorld;
    float d2 = dot(d, d), rr = P.posRadius.w * P.posRadius.w;
    if (d2 >= rr) continue;
    float w = 1.0 - (d2 * d2) / (rr * rr);
    spec += brdf(N, V, d * inversesqrt(max(d2, 1e-6)), vec3(0.01, 0.02, 0.02), vec3(0.035), 0.004, ndv, vec3(1)) * P.color.rgb * (PI * w * w / (d2 + 0.35)) * lightShadow(P.posRadius.xyz, vWorld, near);
  }
  color += min(spec, vec3(6.0));
  if (LEAN) return vec4(color, saturate(max(1.0 - luma(through), fresnel)));
  float lace = texture(uRipple, vWorld.xz * 0.9 + s * 0.4 + F.eyeTime.w * 0.012).b;
  float foam = still ? 0.0 : smoothstep(0.11, 0.0, deep) * smoothstep(0.42, 0.62, lace) * 0.5;
  color += foam * (sun * 0.05 + irradiance(vec3(0, 1, 0)) * F.sky.rgb * F.params.x * 0.35);
  float a = max(max(1.0 - luma(through), fresnel), foam);
  return vec4(color, saturate(a));
}
// True if it is true for all four pixels of a block, so that both ways through a branch can still tell how fast a texture runs by.
bool allFour(bool one) {
  float k = one ? 1.0 : 0.0;
  k *= dFdxFine(k) == 0.0 ? 1.0 : 0.0;
  return k > 0.0 && dFdyFine(k) == 0.0;
}
// What the fog of war leaves of a colour: grey and flat, unlike a sun shadow.
vec3 veiled(vec3 color) {
  float t = F.eyeTime.w;
  float mist = LEAN ? valueNoise(vec3(vWorld.xz * 0.8 + vec2(t * 0.16, t * 0.07), t * 0.12)) : valueNoise(vec3(vWorld.xz * 0.55 + vec2(t * 0.16, t * 0.07), t * 0.10)) * 0.65 + valueNoise(vec3(vWorld.xz * 1.4 - vec2(t * 0.12, -t * 0.09), t * 0.14)) * 0.35;
  return vec3(min(luma(color), 0.6)) * vec3(0.15, 0.175, 0.205) + vec3(0.015, 0.0185, 0.0235) * (0.25 + 2.2 * mist * mist);
}
// The end of every colour that belongs to the arena: the shade outside, the air in between and the fog of war.
vec3 throughAir(vec3 color, uint kind) {
  if (F.stage.x > 0.0 && kind != 1u) {   // the ground outside the arena falls into shade and leads the eye inwards
    float outside = length(max(abs(vWorld.xz) - F.stage.xy - 0.6, vec2(0)));
    color *= mix(vec3(1), vec3(0.54, 0.61, 0.74), smoothstep(0.0, 6.0, outside));
  }
  float fog = 1.0 - exp(-F.fog.w * length(F.eyeTime.xyz - vWorld));
  return mix(color, F.fog.rgb, fog);
}
void main() {
  InstanceRec r = inst[vInst];
  if (ANY && THROUGH(r)) {
    float edge = 1.0 - abs(dot(normalize(vNormal), normalize(F.eyeTime.xyz - vWorld)));
    float scan = 0.72 + 0.28 * sin(vWorld.y * 46.0 - F.eyeTime.w * 7.0);
    float a = (0.10 + 0.75 * edge * edge) * scan * r.tint.a;
    oColor = vec4(r.rimScale.rgb * a, a * 0.55);
    return;
  }
  vec4 base = texture(uBase, uvFor(0, vUv)) * M.baseColor * vColor * r.tint;
  float alpha = ANY && (M.flags.x == 2u || r.tint.a < 0.999) ? saturate(base.a) : 1.0;
  if (alpha < 0.002) discard;
  if (KIND(r) == 1u) base.rgb = pow(base.rgb, vec3(0.8));   // lifts dark armour off the ground without bleaching light skin
  if (!ARENA && DYE(r) != 0u) {   // skin and leather keep their colour: red over green over blue, and neither grey nor glaring
    vec3 dye = vec3(DYE(r) >> 11, (DYE(r) >> 5) & 63u, DYE(r) & 31u) / vec3(31.0, 63.0, 31.0);
    float strong = (base.r - base.b) / max(base.r, 1e-3), between = (base.g - base.b) / max(base.r - base.b, 1e-3), l = luma(base.rgb);
    float skin = smoothstep(0.24, 0.36, strong) * (1.0 - smoothstep(0.80, 0.92, strong)) * smoothstep(0.12, 0.24, between) * (1.0 - smoothstep(0.62, 0.74, between)) * step(base.g, base.r) * smoothstep(0.05, 0.12, l);
    base.rgb = mix(base.rgb, dye * (l / max(luma(dye), 0.05)), 0.82 * (1.0 - skin));
  }
  float dissolveEdge = 0.0;
  if (!ARENA && r.flashDissolve.w > 0.0) {
    float n = dissolveNoise(vLocal);
    if (alpha < 1.0 && n < r.flashDissolve.w) discard;
    float w = max(fwidth(n), 1e-3);
    if (n - r.flashDissolve.w * (1.0 + w) < -0.5 * w) discard;   // gone in the depth pass too, but a face that lies in the ground would still pass its test
    dissolveEdge = 1.0 - smoothstep(0.0, 0.11, n - r.flashDissolve.w);
  }
  if (r.flashDissolve.w < 0.0 && alpha < 1.0) alpha *= solidBefore(vWorld);
  vec3 V = normalize(F.eyeTime.xyz - vWorld);
  vec3 N = normalize(vNormal);
  float facing = gl_FrontFacing ? 1.0 : -1.0;
  N *= facing;
  vec3 Ng = N;
  bool settles = F.cover.w > 0.5 && KIND(r) == 0u && M.flags.x == 0u && M.flags.y == 0u && M.flags.w == 0u;
  float rim = 0.0, hidden = 0.0;
  if (KIND(r) != 1u) {   // fog of war; the game itself fades fighters it hides
    bool whole = SMALL(r) && vWorld.y > 0.08;   // a small prop is in the fog or out of it, never cut in half
    hidden = hiddenFromPlayer(whole ? vec3(r.row0.w, 1.0, r.row2.w) : vWorld, whole ? 1.0 : 2.1, r.near.xy, rim);
    if (whole) rim = 0.0;
  }
  // Of what the fog covers only a little grey gets through: no use in working out how it shines.
  bool dull = !FIGURE && allFour(hidden > 0.998 && settles && alpha >= 1.0 && r.flashDissolve.w <= 0.0);
  if (dull) hidden = 1.0, rim = 0.0;
  float metal = 0.0, rough = 0.8, occ = 1.0, mirror = 0.0;
  vec3 emissive = vec3(0);
  bool wet = ANY && M.flags.w == 1u, leaves = KIND(r) == 2u, unlit = M.flags.y != 0u;
  if (!dull) {
    if (M.tex[2].o.w > 0.5) {
      vec3 T = vTangent.xyz - vNormal * dot(vNormal, vTangent.xyz);
      float tl = dot(T, T);
      if (tl > 1e-8) {
        T *= inversesqrt(tl);
        vec3 B = cross(normalize(vNormal), T) * vTangent.w;
        vec3 t = vec3(texture(uNormal, uvFor(2, vUv)).xy * 2.0 - 1.0, 0.0);
        t.z = sqrt(max(1.0 - dot(t.xy, t.xy), 0.0));   // compressed normals come without it
        t.xy *= M.emissive.w;
        N = normalize(T * t.x + B * t.y + normalize(vNormal) * max(t.z, 0.01)) * facing;
      }
    }
    metal = M.mr.x, rough = M.mr.y;
    if (M.tex[1].o.w > 0.5) {
      vec4 t = texture(uMetalRough, uvFor(1, vUv));
      rough *= t.g; metal *= t.b;
      if (M.tex[3].o.w > 1.5) occ = 1.0 + M.mr.z * (t.r - 1.0);       // the creases come along in the same picture
    }
    if (!LEAN && M.tex[3].o.w == 1.0) occ = 1.0 + M.mr.z * (texture(uOcclusion, uvFor(3, vUv)).r - 1.0);
    emissive = M.emissive.rgb;
    if (M.flags.w == 2u) emissive *= vColor.rgb;
    if (M.tex[4].o.w > 0.5) emissive *= texture(uEmissive, uvFor(4, vUv)).rgb;
    emissive *= uintBitsToFloat(r.misc.w);
    metal = saturate(metal);
  }
  vec4 ground = F.cover.w > 0.5 && !FIGURE ? coverAt(vWorld.xz) : vec4(0.0, 0.0, 0.0, 1.0);
  if (settles) mirror = !RICH ? settleLean(ground, vColor.a, Ng, saturate(luma(vColor.rgb) * 1.4), base.rgb, N, rough, metal, occ) : settle(ground, vColor.a, Ng, saturate(luma(vColor.rgb) * 1.4), base.rgb, N, rough, metal, occ);
  // The sun, looked at in one place for everything it falls on, because this is the longest part of the work.
  vec3 L = F.sunDir.xyz, sun = vec3(0);
  float g = saturate(dot(Ng, L)), ndl = dot(N, L);
  if (luma(F.sunColor.rgb) > 0.0 && !(unlit && !wet) && (wet || leaves || g > 0.0 && (dull || ndl > 0.0))) {
    sun = F.sunColor.rgb * sunShadow(IN_HAND(r) && !wet && !leaves ? vWorld + L * 0.9 : vWorld, wet ? vec3(0, 1, 0) : leaves ? L : Ng, wet ? L.y : leaves ? 1.0 : g);   // in hand: past the body it belongs to
    if (!leaves || wet) sun *= canopyLight(vWorld);
    if (!leaves && !wet) sun *= smoothstep(0.0, 0.1, g);
  }
  rough = clamp(rough, KIND(r) == 2u ? 0.8 : 0.05, 1.0);   // moving leaves must not glitter
  // Widen the lobe where normals vary within a pixel, which stops sparkling highlights (Tokuyoshi & Kaplanyan).
  vec3 dx = dFdx(N), dy = dFdy(N);
  float a = rough * rough;
  float brim = fwidth(mirror > 0.5 ? 1.0 : 0.0);      // where a puddle ends the normals jump, but nothing there is rough: it would be lined with sunlight
  float a2 = saturate(a * a + (brim > 0.0 ? 0.0 : min(0.5 * (dot(dx, dx) + dot(dy, dy)), 0.18)));
  rough = sqrt(sqrt(a2));

  vec3 color;
  if (dull) {
    float open = mix(ground.a, 1.0, smoothstep(0.05, 1.6, vWorld.y)), ssao = LEAN ? 1.0 : textureLod(uAo, gl_FragCoord.xy * F.screen.zw, 0.0).r;
    color = base.rgb * (irradiance(N) * F.sky.rgb * (F.params.x * open * ssao) + sun * (saturate(ndl) / PI)) * mix(1.0, ssao, 0.35);
  } else if (wet) { vec4 w = water(V, sun, r.misc.y, r.near.zw); color = w.rgb / max(w.a, 1e-3); alpha = w.a; }
  else if (unlit) color = base.rgb + emissive;
  else {
    vec3 f0 = mix(vec3(0.04 + 0.10 * mirror), base.rgb, metal);
    vec3 diffuse = base.rgb * (1.0 - metal);
    float ndv = max(dot(N, V), 1e-3);
    vec2 ab;
    if (LEAN) {   // Karis, "Physically Based Shading on Mobile"
      vec4 k = rough * vec4(-1.0, -0.0275, -0.572, 0.022) + vec4(1.0, 0.0425, 1.04, -0.04);
      ab = vec2(-1.04, 1.04) * (min(k.x * k.x, exp2(-9.28 * ndv)) * k.x + k.y) + k.zw;
    } else ab = textureLod(uBrdf, vec2(ndv, rough), 0.0).rg;
    vec3 energy = 1.0 + f0 * (1.0 / max(ab.x + ab.y, 0.05) - 1.0);
    vec3 lit = vec3(0);
    if (leaves) {   // the sun shines through leaves
      lit += diffuse / PI * sun * (0.55 + 0.45 * saturate(abs(dot(Ng, L)))) * mix(vec3(1), vec3(1.25, 1.0, 0.55), saturate(-dot(Ng, L)));
    } else if (ndl > 0.0 && g > 0.0) lit += brdf(N, V, L, diffuse, f0, a2, ndv, energy) * sun;
    for (uint mask = r.misc.y; mask != 0u; mask &= mask - 1u) {
      Light P = F.lights[findLSB(mask)];
      vec3 d = P.posRadius.xyz - vWorld;
      float d2 = dot(d, d), rr = P.posRadius.w * P.posRadius.w;
      if (d2 >= rr) continue;
      float w = 1.0 - (d2 * d2) / (rr * rr);
      float power = PI * w * w / (d2 + 0.35);
      vec3 to = d * inversesqrt(max(d2, 1e-6));
      lit += (LEAN ? diffuse * (max(dot(N, to), 0.0) / PI) : brdf(N, V, to, diffuse, f0, a2, ndv, energy)) * P.color.rgb * power * (power * luma(P.color.rgb) > (RICH ? 0.02 : 0.12) ? lightShadow(P.posRadius.xyz, vWorld, r.near.zw) : 1.0);   // nobody sees the shadow of next to nothing
    }
    float ssao = LEAN || M.flags.x == 2u && alpha < 0.98 || IN_HAND(r) ? 1.0 : textureLod(uAo, gl_FragCoord.xy * F.screen.zw, 0.0).r;
    float ao = min(occ, ssao);
    float so = LEAN ? ao : saturate(pow(ndv + ao, exp2(-16.0 * rough - 1.0)) - 1.0 + ao);
    // Bounced light keeps bright surfaces from going grey in the creases (Jimenez et al.).
    vec3 ka = 2.0404 * diffuse - 0.3324, kb = -4.7951 * diffuse + 0.6417, kc = 2.7552 * diffuse + 0.6903;
    vec3 aoc = max(vec3(ao), ((ao * ka + kb) * ao + kc) * ao);
    vec3 R = reflect(-V, N);
    vec3 spec = textureLod(uEnv, mix(R, N, a * 0.4), rough * F.envInfo.x).rgb;
    float horizon = saturate(1.0 + dot(R, Ng)); horizon *= horizon;
    if (F.cover.w > 0.5 && KIND(r) != 1u) { float open = mix(ground.a, 1.0, smoothstep(0.05, 1.6, vWorld.y)); aoc *= open; so *= open; }
    vec3 gloss = (f0 * ab.x + ab.y) * energy;
    if (!FIGURE && mirror > 0.5) lit += mirrored(vWorld + Ng * 0.02, R, rough * F.envInfo.x, so * horizon) * gloss, spec = vec3(0);
    lit += (irradiance(N) * diffuse * aoc + spec * gloss * so * horizon) * F.sky.rgb * (F.params.x * (IN_HAND(r) ? 0.85 : KIND(r) == 1u ? 2.0 : 1.0));   // fighters get extra fill so they read against the ground
    color = lit * mix(1.0, ssao, 0.35) + emissive;
  }
  if (!dull) {
    float grazing = 1.0 - saturate(dot(Ng, V));
    float broad = 1.0 - smoothstep(0.12, 0.7, length(fwidth(vNormal)));
    if (KIND(r) == 1u && !IN_HAND(r)) color += vec3(0.50, 0.66, 1.0) * (pow(grazing, 2.5) * saturate(dot(Ng, normalize(vec3(0.35, 0.7, -0.75)))) * broad * 1.3);  // cool light from behind
    if (dot(r.rimScale.rgb, vec3(1)) > 0.0 && !IN_HAND(r)) {
      // Only broad surfaces catch the rim. On armour made of many small plates every edge would light up and the fighter would look speckled.
      float t = smoothstep(0.42, 1.0, grazing) * broad;
      color += r.rimScale.rgb * (t * t * (0.75 + 0.25 * N.y) * 1.15);
    }
    color += r.flashDissolve.rgb * (0.55 + 0.9 * grazing);
    if (!ARENA && dissolveEdge > 0.0) {
      vec3 hot = dot(r.rimScale.rgb, vec3(1)) > 0.0 ? r.rimScale.rgb / max(max(r.rimScale.r, max(r.rimScale.g, r.rimScale.b)), 1e-3) : vec3(0.8, 0.45, 0.22);
      color = mix(color, color * 0.15, saturate(dissolveEdge * 2.0)) + mix(hot, vec3(1), dissolveEdge * dissolveEdge * 0.5) * (dissolveEdge * dissolveEdge * 1.6);
    }
  }
  color = throughAir(color, KIND(r));
  if (hidden > 0.0) color = mix(color, veiled(color), hidden) + vec3(0.030, 0.040, 0.052) * (rim * (1.0 - smoothstep(0.15, 0.4, vWorld.y)));   // a thin line shows where sight ends
  if (LEAN && !IN_HAND(r)) { vec4 air = haze(vWorld); color = color * (1.0 - air.a) + air.rgb; }
  oColor = vec4(min(color, vec3(200.0)) * alpha, alpha);
}
