#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(set = 1, binding = 0) uniform sampler2D uHdr;
layout(set = 1, binding = 1) uniform sampler2D uBloom;
layout(constant_id = 1) const uint LEVEL = 2u;   // as in forward.frag
// Most pictures need none of what blind hunters, lamps, cameras, other times and the closing edge ask for. They get a version without all of it.
layout(constant_id = 2) const uint SPECIAL = 1u;
const bool PLAIN = SPECIAL == 0u;
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 oColor;
// ACES fitted by Stephen Hill (MIT licence).
vec3 aces(vec3 c) {
  c = vec3(dot(c, vec3(0.59719, 0.35458, 0.04823)), dot(c, vec3(0.07600, 0.90834, 0.01566)), dot(c, vec3(0.02840, 0.13383, 0.83777)));
  c = (c * (c + 0.0245786) - 0.000090537) / (c * (0.983729 * c + 0.4329510) + 0.238081);
  return saturate(vec3(dot(c, vec3(1.60475, -0.53108, -0.07367)), dot(c, vec3(-0.10208, 1.10813, -0.00605)), dot(c, vec3(-0.00327, -0.07276, 1.07602))));
}
vec3 toSrgb(vec3 c) { return mix(c * 12.92, 1.055 * pow(max(c, vec3(0)), vec3(1.0 / 2.4)) - 0.055, greaterThan(c, vec3(0.0031308))); }
// How sharply the depth bends at this pixel, in metres; flat ground gives 0 however slanted.
float bend(vec2 uv, float px) {
  vec2 o = F.screen.zw * px;
  float z = textureLod(uDepth, uv, 0.0).r;
  float l = textureLod(uDepth, uv - vec2(o.x, 0), 0.0).r, r = textureLod(uDepth, uv + vec2(o.x, 0), 0.0).r;
  float u = textureLod(uDepth, uv - vec2(0, o.y), 0.0).r, d = textureLod(uDepth, uv + vec2(0, o.y), 0.0).r;
  float v = viewDepth(z);
  return (abs(l + r - 2.0 * z) + abs(u + d - 2.0 * z)) * v * v / abs(F.proj[3][2]);
}
float smoke(vec3 p) { return valueNoise(p) * 0.55 + valueNoise(p * 2.1 + 5.3) * 0.3 + valueNoise(p * 4.3 + 11.9) * 0.15; }
// What a blind hunter makes of the scene. Tone-mapped colour.
vec3 heard(vec3 seen) {
  float px = F.screen.y / 1080.0, t = F.eyeTime.w;
  vec3 p = worldFromDepth(vUv, textureLod(uDepth, vUv, 0.0).r);
  float away = distance(p.xz, F.vision.xy);
  // Outlines: soft, with patches missing, fading with distance. An echo lifts them as it runs outwards.
  float line = 0.0;
  for (int i = 0; i < 3; ++i) line += smoothstep(0.25, 1.1, bend(vUv, (1.5 + 2.5 * float(i)) * px)) * (0.45 - 0.13 * float(i));
  float self = 1.0 - smoothstep(0.9, 1.5, away);
  float broken = smoothstep(0.42, 0.68, smoke(vec3(p.xz * 0.55, t * 0.08)));
  float echo = exp(-pow((away - F.hearing.z * 11.0) * 0.8, 2.0)) * exp(-F.hearing.z * 1.1);
  vec3 c = vec3(0.30, 0.42, 0.52) * line * mix(broken * (0.05 + 0.16 * exp(-away * 0.16)) + 0.5 * echo * broken, 0.42, self);
  c += vec3(0.05, 0.075, 0.10) * echo * 0.35;
  c += luma(seen) * vec3(0.05, 0.065, 0.08) * self;
  // Sounds: a light where each was made. It falls on the ground and on whatever stands there, with a little drifting smoke around its heart.
  float aspect = F.screen.x * F.screen.w;
  vec3 fall = vec3(0), heart = vec3(0);
  for (int i = 0; i < int(F.hearing.y); ++i) {
    vec4 s = F.sounds[i].posRadius, tint = F.sounds[i].color, h = F.vp[0] * vec4(s.xyz, 1.0);
    vec3 to = (p - s.xyz) / (s.w * 1.15);
    fall += tint.rgb * exp(-dot(to, to));
    if (h.w <= 0.1) continue;
    float radius = s.w * 0.62 * abs(F.proj[1][1]) * 0.5 / h.w;
    vec2 q = (vUv - (h.xy / h.w * 0.5 + 0.5)) * vec2(aspect, 1.0) / radius;
    if (dot(q, q) > 2.6) continue;
    vec2 bent = q + (vec2(smoke(vec3(q * 1.3, tint.w + t * 0.5)), smoke(vec3(q * 1.3 + 7.7, tint.w + 3.0 + t * 0.5))) - 0.5) * 1.3;
    float d = length(bent), n = smoke(vec3(bent * 2.2, tint.w * 1.7 - t * 0.35));
    float body = smoothstep(1.0, 0.15, d + (n - 0.5) * 0.9) * (0.25 + 0.75 * smoothstep(0.3, 0.75, n));
    heart += tint.rgb * (body * 0.16 + exp(-dot(bent, bent) * 11.0) * 0.5);
  }
  c += fall / (1.0 + 0.5 * luma(fall)) * (seen * 1.35 + luma(seen) * 0.2 + 0.03 + 0.35 * line);    // many at once don't glare
  c += heart / (1.0 + 0.9 * luma(heart));
  return c;
}
// What the lamps show. Elsewhere, in the dark, the eye makes out next to nothing and no colours; only what shines by itself gets through.
vec3 underLamps(vec3 c, vec2 uv) {
  vec3 p = worldFromDepth(uv, textureLod(uDepth, uv, 0.0).r);
  float light = 1.0 - smoothstep(F.dark.y * 0.55, F.dark.y * 1.45, distance(p.xz, F.vision.xy)), glow = 0.0;
  for (int i = 0; i < int(F.dark.z); ++i) {
    float l = lampLight(i, p.xz);
    light = max(light, l);
    glow = max(glow, l * uintBitsToFloat(F.lamps[i].walls.z));
  }
  c *= 1.0 + glow * vec3(1.30, 0.95, 0.50);
  light = max(light, smoothstep(1.6, 6.0, luma(c)));
  return mix(c, mix(luma(c) * vec3(0.030, 0.038, 0.052), c, light), F.dark.x);
}
// The edge of the safe area, a jaw that closes. rgb: the light of the line on the ground and of the curtain over it; a: how far this place is eaten away.
float embers(float along, float up, float t) { return valueNoise(vec3(along * 1.1, up * 0.9 - t * 1.1, t * 0.35)) * 0.62 + valueNoise(vec3(along * 3.1, up * 2.4 - t * 2.3, 5.0 + t * 0.6)) * 0.38; }
vec4 jaw(vec2 uv, out vec3 p) {
  vec3 eye = F.eyeTime.xyz;
  float depth = textureLod(uDepth, uv, 0.0).r, t = F.eyeTime.w;
  bool flat_ = F.page.x > 0.0;
  p = worldFromDepth(uv, flat_ ? 1.0 : depth);
  vec3 ray = p - eye;
  if (flat_) p = eye + ray * (-eye.y / ray.y), ray = p - eye;
  float far = length(ray), px = 2.0 * far / (abs(F.proj[1][1]) * F.window.y);        // metres in a pixel
  vec2 from = p.xz - F.maw.xy;
  float l = length(from), d = l - F.maw.z, around = atan(from.y, from.x) * F.maw.z, beat = 0.86 + 0.14 * sin(t * 4.0);
  float low_ = 1.0 - smoothstep(4.0, 11.0, p.y);                                      // the sky and high towers stay as they are, seen from inside
  if (distance(eye.xz, F.maw.xy) > F.maw.z && !flat_) low_ = max(low_, 0.75);
  else if (depth >= 1.0 && !flat_) low_ = 0.75 * exp(-max(ray.y / far, 0.0) * 9.0), p = eye + ray / far * 30.0;       // a red haze over the horizon
  vec3 light = vec3(0);
  if (d > -6.0 && d < 9.0) {
    float n = valueNoise(vec3(p.xz * 1.7, t * 0.5)), line = max(0.055, px * 1.1);
    float core = 1.0 - smoothstep(line * 0.5, line * 1.6, abs(d));
    light += vec3(2.6, 0.62, 0.16) * core * beat * (0.7 + 0.6 * n);
    light += vec3(0.95, 0.16, 0.045) * exp(-abs(d) * (d > 0.0 ? 1.5 : 3.2)) * (0.30 + 0.45 * n) * beat * low_;
    if (d > 0.0 && p.y < 1.0) {                                                        // cracks that run together towards the edge
      float web = 1.0 - abs(2.0 * valueNoise(vec3(p.xz * 0.85, 3.0)) - 1.0), fine = 1.0 - abs(2.0 * valueNoise(vec3(p.xz * 2.3, 8.0)) - 1.0);
      light += vec3(1.5, 0.24, 0.06) * (pow(web, 26.0) + 0.5 * pow(fine, 30.0)) * exp(-d * 0.38) * (0.55 + 0.45 * sin(t * 1.7 - d * 1.4));
    }
  }
  if (flat_) {                                                                         // on the page it bites with a row of teeth
    float n = max(8.0, round(6.28318 * F.maw.z / 1.5)), at = abs(fract(atan(from.y, from.x) / 6.28318 * n) - 0.5) * 2.0, s = d / 1.7;
    float tooth = s > 0.0 && s < 1.0 ? smoothstep(0.06, -0.06, at - (0.10 + 0.80 * pow(s, 0.75))) * (1.0 - smoothstep(0.75, 1.0, s)) : 0.0;
    light += vec3(0.62, 0.52, 0.40) * tooth * (0.55 + 0.45 * at);
  } else if (F.maw.z > 0.05) {                                                         // the curtain: where the ray goes through the upright cylinder over the line
    vec2 o = eye.xz - F.maw.xy, w = ray.xz;
    float a = dot(w, w), b = dot(o, w), c = dot(o, o) - F.maw.z * F.maw.z, q = b * b - a * c;
    if (a > 1e-6 && q > 0.0) for (int i = 0; i < 2; ++i) {
      float k = (-b + (i == 0 ? -sqrt(q) : sqrt(q))) / a;
      if (k <= 0.0 || k >= 0.9995) continue;
      vec3 h = eye + ray * k;
      const float TALL = 3.4;
      if (h.y < 0.0 || h.y > TALL) continue;
      float up = h.y / TALL, along = atan(h.z - F.maw.y, h.x - F.maw.x) * F.maw.z, n = embers(along, h.y, t);
      float body = smoothstep(0.25 + 0.55 * up, 0.75 + 0.35 * up, n) * (1.0 - up) * (1.0 - 0.72 * abs(ray.y) / far) * smoothstep(0.0, 2.5, k * far);
      light += mix(vec3(0.55, 0.06, 0.02), vec3(1.7, 0.42, 0.10), n * (1.0 - up)) * body * 0.75 * beat;
    }
  }
  light *= 1.0 - 0.4 * F.dark.x;                                                       // or it would outshine everything for somebody in the dark
  float gone = d < -0.15 ? 0.0 : d > 1.95 ? 1.0 : smoothstep(0.0, 1.6, d + 0.5 * (valueNoise(vec3(p.xz * 1.3, t * 0.4)) - 0.5) - 0.1);
  return vec4(light, gone * low_) * F.maw.w;
}
// What lies outside loses its colours to a dull red, but whoever stands there can still be made out.
vec3 eaten(vec3 c, vec4 j, vec3 p) {
  if (j.a <= 0.0) return c + j.rgb;
  float rot = valueNoise(vec3(p.xz * 0.5, F.eyeTime.w * 0.12)) * 0.6 + valueNoise(vec3(p.xz * 1.6, 4.0 + F.eyeTime.w * 0.2)) * 0.4;
  return mix(c, (c * 0.30 + luma(c) * vec3(0.52, 0.15, 0.10)) * (0.55 + 0.5 * rot) + vec3(0.018, 0.0025, 0.002) * rot, j.a) + j.rgb;
}
float grain(vec2 p, float t) { return hash31(vec3(p, t)); }
// Seen through a trail camera: no colours, lines, noise and dark corners, and warm while its light is on.
vec3 throughLens(vec3 c, vec2 uv) {
  float t = F.eyeTime.w, l = pow(luma(c), 0.80) * 1.25, line = uv.y * 270.0;
  vec3 look = mix(vec3(0.80, 0.95, 0.98), vec3(1.10, 0.90, 0.60), F.lens.y) * l;
  look = mix(look, c * vec3(1.1, 0.95, 0.75), 0.35 * F.lens.y);
  vec2 cell = floor(uv * max(vec2(480.0, 270.0), F.window.xy * 0.5));
  look += (grain(cell, floor(t * 24.0)) - 0.5) * 0.045;
  look *= 0.90 + 0.10 * cos(line * 2.0 * PI);
  look *= 1.0 + 0.05 * smoothstep(0.06, 0.0, abs(fract(uv.y - t * 0.11) - 0.5));
  vec2 q = uv * 2.0 - 1.0;
  look *= 1.0 - 0.75 * smoothstep(0.55, 1.75, dot(q, q));
  float snow = grain(cell, floor(t * 31.0) + 0.5) * (0.35 + 0.25 * step(0.6, fract(uv.y * 3.0 + t * 5.0)));
  return mix(look, vec3(snow), F.lens.z);
}
// Enlarges the scene with a Catmull-Rom filter in five looks, which keeps edges crisp; held between the nearest pixels, so bright ones get no halo.
vec3 enlarged(vec2 uv) {
  vec2 px = F.screen.zw, at = uv * F.screen.xy, c = floor(at - 0.5) + 0.5, f = at - c, f2 = f * f, f3 = f2 * f;
  vec2 w0 = f2 - 0.5 * (f3 + f), w1 = 1.5 * f3 - 2.5 * f2 + 1.0, w3 = 0.5 * (f3 - f2), w2 = 1.0 - w0 - w1 - w3, w12 = w1 + w2;
  vec2 p0 = (c - 1.0) * px, p12 = (c + w2 / w12) * px, p3 = (c + 2.0) * px;
  vec4 s = vec4(textureLod(uHdr, vec2(p12.x, p0.y), 0.0).rgb, 1.0) * (w12.x * w0.y) + vec4(textureLod(uHdr, vec2(p0.x, p12.y), 0.0).rgb, 1.0) * (w0.x * w12.y)
    + vec4(textureLod(uHdr, p12, 0.0).rgb, 1.0) * (w12.x * w12.y) + vec4(textureLod(uHdr, vec2(p3.x, p12.y), 0.0).rgb, 1.0) * (w3.x * w12.y) + vec4(textureLod(uHdr, vec2(p12.x, p3.y), 0.0).rgb, 1.0) * (w12.x * w3.y);
  ivec2 q = ivec2(c - 0.5), last = ivec2(F.screen.xy) - 1;
  vec3 a = texelFetch(uHdr, clamp(q, ivec2(0), last), 0).rgb, b = texelFetch(uHdr, clamp(q + ivec2(1, 0), ivec2(0), last), 0).rgb;
  vec3 d = texelFetch(uHdr, clamp(q + ivec2(0, 1), ivec2(0), last), 0).rgb, e = texelFetch(uHdr, clamp(q + ivec2(1), ivec2(0), last), 0).rgb;
  return clamp(s.rgb / s.a, min(min(a, b), min(d, e)), max(max(a, b), max(d, e)));
}
// Smooths the steps along edges when every pixel has a single sample (after Lottes, "FXAA", the console version), and enlarges softly on the way.
const float SHARP = 1.4;
vec3 smoothed(vec2 uv) {
  vec2 px = F.screen.zw;
  vec3 m = textureLod(uHdr, uv, 0.0).rgb;
  float k = F.params.y;
  #define TONE(c) (luma(c) * k / (1.0 + luma(c) * k))
  float nw = TONE(textureLod(uHdr, uv + vec2(-0.5, -0.5) * px, 0.0).rgb), ne = TONE(textureLod(uHdr, uv + vec2(0.5, -0.5) * px, 0.0).rgb);
  float sw = TONE(textureLod(uHdr, uv + vec2(-0.5, 0.5) * px, 0.0).rgb), se = TONE(textureLod(uHdr, uv + vec2(0.5, 0.5) * px, 0.0).rgb), l = TONE(m);
  float lo = min(l, min(min(nw, ne), min(sw, se))), hi = max(l, max(max(nw, ne), max(sw, se)));
  // Where nothing has to be smoothed the four neighbours sharpen it instead, by as much as the enlarging blurs it; never past what is there, so no halos.
  if (hi - lo < max(0.03, hi * 0.10)) return m * clamp(1.0 + SHARP * (l - 0.25 * (nw + ne + sw + se)) / max(l, 0.02), 0.8, 1.25);
  vec2 dir = vec2((sw + se) - (nw + ne), (nw + sw) - (ne + se));
  dir /= min(abs(dir.x), abs(dir.y)) + max((nw + ne + sw + se) * 0.03, 0.008);
  dir = clamp(dir, vec2(-4.0), vec2(4.0)) * px;
  vec3 near = 0.5 * (textureLod(uHdr, uv - dir / 6.0, 0.0).rgb + textureLod(uHdr, uv + dir / 6.0, 0.0).rgb);
  vec3 far = 0.5 * near + 0.25 * (textureLod(uHdr, uv - dir * 0.5, 0.0).rgb + textureLod(uHdr, uv + dir * 0.5, 0.0).rgb);
  float f = TONE(far);
  return f < lo || f > hi ? near : far;
}
// Where a place of the picture lies in its facet, for the eye of a fly: xy from the middle of the facet, z 0 there .. 1 at its rim.
vec3 facet(vec2 p) {
  const vec2 r = vec2(1.0, 1.7320508), h = r * 0.5;
  vec2 a = mod(p, r) - h, b = mod(p - h, r) - h, g = dot(a, a) < dot(b, b) ? a : b, e = abs(g);
  return vec3(g, max(dot(e, vec2(0.5, 0.8660254)), e.x) * 2.0);
}
void main() {
  vec2 uv = vUv;
  float slow = max(F.envInfo.w, 0.0), past = max(-F.envInfo.w, 0.0), rim = 0.0, far = 0.0, then = 0.0, wave = 0.0;
  if (!PLAIN && past > 0.0) {                             // a wave runs outwards, and behind it lies another time
    vec2 aspect = vec2(F.screen.x * F.screen.w, 1.0), e = (uv * 2.0 - 1.0) * aspect;
    float r = length(e), front = past * past * 2.5 - 0.05;
    then = smoothstep(front, front - 0.10, r), wave = exp(-pow((r - front) / 0.085, 2.0)) * smoothstep(1.0, 0.85, past);
    uv = clamp(uv - e / max(r, 1e-3) / aspect * wave * 0.035, 0.0, 1.0);
  }
  if (!PLAIN && slow > 0.0) {
    vec2 aspect = vec2(F.screen.x * F.screen.w, 1.0), e = uv * 2.0 - 1.0;
    far = smoothstep(0.62, 1.25, length(e * vec2(0.92, 1.0))) * slow;
    vec3 f = facet(uv * aspect * 13.0);
    rim = smoothstep(0.78, 1.0, f.z) * far;
    uv = clamp(uv - f.xy / (aspect * 13.0) * 0.62 * far, 0.0, 1.0);       // every facet shows a little more than its share
  }
  if (!PLAIN && F.lens.x > 0.0) {                                   // a cheap wide lens, whose picture tears when it is disturbed
    vec2 e = uv * 2.0 - 1.0;
    uv = e * (0.93 + 0.055 * dot(e, e) * F.lens.x) / mix(0.93, 1.04, F.lens.x) * 0.5 + 0.5;
    uv.x += F.lens.z * 0.06 * (grain(vec2(floor(uv.y * 40.0), 3.0), floor(F.eyeTime.w * 24.0)) - 0.5);
    uv = clamp(uv, 0.0, 1.0);
  }
  vec3 c = (LEVEL == 0u ? smoothed(uv) : F.window.x > F.screen.x ? enlarged(uv) : textureLod(uHdr, uv, 0.0).rgb) * F.params.y + textureLod(uBloom, uv, 0.0).rgb * 0.05;
  if (!PLAIN && F.page.x > 0.0) c *= 1.0 - 0.80 * smoothstep(0.35, 1.3, bend(uv, max(1.0, F.screen.y / 900.0)));      // on the flat page everybody is drawn with an outline
  if (!PLAIN && (F.dark.x > 0.0 || F.dark.z > 0.0)) c = underLamps(c, uv);
  vec3 place = vec3(0);
  vec4 maw = !PLAIN && F.maw.w > 0.0 ? jaw(uv, place) : vec4(0);
  if (!PLAIN && F.maw.w > 0.0) c = eaten(c, maw, place);
  vec2 q = vUv * 2.0 - 1.0;
  float r2 = dot(q, q) * 0.5;
  c *= 1.0 - F.params.z * smoothstep(0.15, 1.0, r2) * 1.6 * (1.0 - 0.35 * F.params.z);
  c = aces(c * 1.35);
  float l = luma(c);
  c = mix(vec3(l), c, 0.98);
  c = saturate(c * mix(vec3(0.97, 1.0, 1.035), vec3(1.02, 1.0, 0.965), smoothstep(0.02, 0.55, l)));   // cool shadows, warm lights
  if (!PLAIN && slow > 0.0) {
    float g = luma(c);
    vec3 pale = pow(vec3(g), vec3(1.10, 1.0, 0.94)) * vec3(0.90, 1.0, 1.05);
    c = mix(c, mix(c, pale, 0.74) * 1.04, slow);
    c *= 1.0 - 0.55 * rim - 0.42 * far;
    c += vec3(0.10, 0.16, 0.13) * rim * (1.0 - rim) * 1.6 * (0.4 + g);
  }
  if (!PLAIN && past > 0.0) {                             // silver and sepia, but red stays red and blue stays blue, or nobody would know who is who
    float g = luma(c), much = max(max(c.r, c.g), c.b) - min(min(c.r, c.g), c.b);
    vec3 plate = pow(vec3(g), vec3(0.86, 0.93, 1.10)) * vec3(1.05, 0.985, 0.86);
    vec3 old = mix(plate, c, 0.12 + 0.62 * smoothstep(0.22, 0.55, much));
    vec2 cell = floor(vUv * F.screen.xy / max(1.0, F.screen.y / 540.0));
    old += (grain(cell, floor(F.eyeTime.w * 14.0)) - 0.5) * 0.045;
    old *= 1.0 - 0.50 * smoothstep(0.30, 1.15, r2);
    old += vec3(0.022, 0.016, 0.008);
    float own = F.mirror.w > 0.0 ? 1.0 - smoothstep(0.62, 1.0, length((uv - F.mirror.yz) * vec2(F.screen.x * F.screen.w, 0.82)) / F.mirror.w) : 0.0;      // whoever came here has brought the colours along
    c = mix(c, mix(old, c * vec3(1.06, 1.04, 1.0), own), then) + vec3(0.62, 0.74, 1.0) * wave * 0.55;
  }
  float hurt = saturate(F.params.w);
  if (hurt > 0.0) {
    vec2 e = abs(q);
    float edge = smoothstep(0.58, 1.22, pow(pow(e.x, 5.0) + pow(e.y, 5.0), 0.2) + 0.12 * r2);
    c = mix(c, vec3(0.34, 0.006, 0.005) + c * vec3(0.55, 0.06, 0.05), edge * hurt);
    c = mix(c, vec3(luma(c)) * vec3(1.15, 0.9, 0.9), 0.25 * hurt);
  }
  if (!PLAIN && F.hearing.x > 0.0) c = mix(c, saturate(heard(c) * (1.0 - 0.6 * maw.a) + maw.rgb * 0.16), F.hearing.x);     // it can be heard gnawing
  if (!PLAIN && F.lens.x > 0.0) c = mix(c, saturate(throughLens(c, vUv)), F.lens.x);
  c = toSrgb(c);
  // Triangular noise of one 8-bit step hides banding in dark gradients.
  vec2 p = gl_FragCoord.xy + fract(F.eyeTime.w) * 61.0;
  if (LEVEL == 0u) {      // the same for all three colours
    vec2 two = fract(52.9829189 * fract(vec2(dot(p, vec2(0.06711056, 0.00583715)), dot(p.yx + 7.1, vec2(0.06711056, 0.00583715)))));
    oColor = vec4(c + (two.x + two.y - 1.0) / 255.0, 1.0);
    return;
  }
  vec3 n1 = fract(52.9829189 * fract(vec3(dot(p, vec2(0.06711056, 0.00583715)), dot(p + 17.3, vec2(0.06711056, 0.00583715)), dot(p + 41.7, vec2(0.06711056, 0.00583715)))));
  vec3 n2 = fract(52.9829189 * fract(vec3(dot(p.yx + 7.1, vec2(0.06711056, 0.00583715)), dot(p.yx + 29.9, vec2(0.06711056, 0.00583715)), dot(p.yx + 53.2, vec2(0.06711056, 0.00583715)))));
  oColor = vec4(c + (n1 + n2 - 1.0) / 255.0, 1.0);
}
