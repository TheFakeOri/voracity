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

// 7x7 tent filter built from 16 bilinear comparisons (Castano, "Shadow Mapping Summary").
float tap(vec2 base, float u, float v, float z, float inv) { return texture(uShadow, vec3(base + vec2(u, v) * inv, z)); }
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
  float sum = 0.0;
  for (int y = 0; y < 4; ++y)
    for (int x = 0; x < 4; ++x) sum += uw[x] * vw[y] * tap(base, u[x], v[y], c.z, inv);
  return sum / 2704.0;
}
float sunShadow(vec3 p, vec3 n, float ndl) {
  if (F.sunColor.w < 0.5) return 1.0;
  float slope = sqrt(1.0 - ndl * ndl);
  vec4 c = F.shadowMat * vec4(p + n * F.sunDir.w * (1.0 + 3.0 * slope), 1.0);
  vec2 e = abs(c.xy * 2.0 - 1.0);
  float edge = max(e.x, e.y);
  if (edge >= 1.0 || c.z >= 1.0) return 1.0;
  return mix(shadowFilter(vec3(c.xy, c.z)), 1.0, smoothstep(0.92, 1.0, edge));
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
  vec2 sway = vec2(sin(t * 0.55), cos(t * 0.43)) * 0.12;
  float cloud = valueNoise(vec3(q * 0.16 + t * 0.035, t * 0.02));
  float leaves = valueNoise(vec3(q * 0.62 + sway, t * 0.06)) * 0.62 + valueNoise(vec3(q * 1.7 + sway * 2.2, 5.0 + t * 0.09)) * 0.38;
  float open = smoothstep(0.34, 0.60, leaves * 0.62 + cloud * 0.38);
  return mix(1.0, mix(0.10, 1.12, open), F.sky.w);
}
float lightShadow(vec3 light, vec3 p) {
  float lit = 1.0;
  for (int i = 0; i < int(F.stage.z); ++i) {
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
void main() {
  InstanceRec r = inst[vInst];
  vec4 base = texture(uBase, uvFor(0, vUv)) * M.baseColor * vColor * r.tint;
  float alpha = (M.flags.x == 2u || r.tint.a < 0.999) ? saturate(base.a) : 1.0;
  if (alpha < 0.002) discard;
  if (r.misc.w == 1u) base.rgb = pow(base.rgb, vec3(0.8));   // lifts dark armour off the ground without bleaching light skin
  float dissolveEdge = 0.0;
  if (r.flashDissolve.w > 0.0) {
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
  if (M.tex[2].o.w > 0.5) {
    vec3 T = vTangent.xyz - vNormal * dot(vNormal, vTangent.xyz);
    float tl = dot(T, T);
    if (tl > 1e-8) {
      T *= inversesqrt(tl);
      vec3 B = cross(normalize(vNormal), T) * vTangent.w;
      vec3 t = texture(uNormal, uvFor(2, vUv)).xyz * 2.0 - 1.0;
      t.xy *= M.emissive.w;
      N = normalize(T * t.x + B * t.y + normalize(vNormal) * max(t.z, 0.01)) * facing;
    }
  }
  float metal = M.mr.x, rough = M.mr.y;
  if (M.tex[1].o.w > 0.5) { vec4 t = texture(uMetalRough, uvFor(1, vUv)); rough *= t.g; metal *= t.b; }
  float occ = 1.0;
  if (M.tex[3].o.w > 0.5) occ = 1.0 + M.mr.z * (texture(uOcclusion, uvFor(3, vUv)).r - 1.0);
  vec3 emissive = M.emissive.rgb;
  if (M.tex[4].o.w > 0.5) emissive *= texture(uEmissive, uvFor(4, vUv)).rgb;
  emissive *= r.extra.x;
  metal = saturate(metal);
  rough = clamp(rough, r.misc.w == 2u ? 0.8 : 0.05, 1.0);   // moving leaves must not glitter
  // Widen the lobe where normals vary within a pixel, which stops sparkling highlights (Tokuyoshi & Kaplanyan).
  vec3 dx = dFdx(N), dy = dFdy(N);
  float a = rough * rough;
  float a2 = saturate(a * a + min(0.5 * (dot(dx, dx) + dot(dy, dy)), 0.18));
  rough = sqrt(sqrt(a2));

  vec3 color;
  if (M.flags.y != 0u) color = base.rgb + emissive;
  else {
    vec3 f0 = mix(vec3(0.04), base.rgb, metal);
    vec3 diffuse = base.rgb * (1.0 - metal);
    float ndv = max(dot(N, V), 1e-3);
    vec2 ab = textureLod(uBrdf, vec2(ndv, rough), 0.0).rg;
    vec3 energy = 1.0 + f0 * (1.0 / max(ab.x + ab.y, 0.05) - 1.0);
    vec3 L = F.sunDir.xyz;
    float ndl = dot(N, L);
    vec3 lit = vec3(0);
    if (ndl > 0.0 && luma(F.sunColor.rgb) > 0.0) {
      float g = saturate(dot(Ng, L));
      lit += brdf(N, V, L, diffuse, f0, a2, ndv, energy) * F.sunColor.rgb * sunShadow(vWorld, Ng, g) * canopyLight(vWorld) * smoothstep(0.0, 0.1, g);
    }
    for (uint mask = r.misc.y; mask != 0u; mask &= mask - 1u) {
      Light P = F.lights[findLSB(mask)];
      vec3 d = P.posRadius.xyz - vWorld;
      float d2 = dot(d, d), rr = P.posRadius.w * P.posRadius.w;
      if (d2 >= rr) continue;
      float w = 1.0 - (d2 * d2) / (rr * rr);
      lit += brdf(N, V, d * inversesqrt(max(d2, 1e-6)), diffuse, f0, a2, ndv, energy) * P.color.rgb * (PI * w * w / (d2 + 0.35)) * lightShadow(P.posRadius.xyz, vWorld);
    }
    float ssao = M.flags.x == 2u && alpha < 0.98 ? 1.0 : textureLod(uAo, gl_FragCoord.xy * F.screen.zw, 0.0).r;
    float ao = min(occ, ssao);
    float so = saturate(pow(ndv + ao, exp2(-16.0 * rough - 1.0)) - 1.0 + ao);
    // Bounced light keeps bright surfaces from going grey in the creases (Jimenez et al.).
    vec3 ka = 2.0404 * diffuse - 0.3324, kb = -4.7951 * diffuse + 0.6417, kc = 2.7552 * diffuse + 0.6903;
    vec3 aoc = max(vec3(ao), ((ao * ka + kb) * ao + kc) * ao);
    vec3 R = reflect(-V, N);
    vec3 spec = textureLod(uEnv, mix(R, N, a * 0.4), rough * F.envInfo.x).rgb;
    float horizon = saturate(1.0 + dot(R, Ng)); horizon *= horizon;
    lit += (irradiance(N) * diffuse * aoc + spec * (f0 * ab.x + ab.y) * energy * so * horizon) * F.sky.rgb * (F.params.x * (r.misc.w == 1u ? 2.0 : 1.0));   // fighters get extra fill so they read against the ground
    color = lit * mix(1.0, ssao, 0.35) + emissive;
  }
  float grazing = 1.0 - saturate(dot(Ng, V));
  float broad = 1.0 - smoothstep(0.12, 0.7, length(fwidth(vNormal)));
  if (r.misc.w == 1u) color += vec3(0.50, 0.66, 1.0) * (pow(grazing, 2.5) * saturate(dot(Ng, normalize(vec3(0.35, 0.7, -0.75)))) * broad * 1.3);  // cool light from behind
  if (dot(r.rimScale.rgb, vec3(1)) > 0.0) {
    // Only broad surfaces catch the rim. On armour made of many small plates every edge would light up and the fighter would look speckled.
    float t = smoothstep(0.42, 1.0, grazing) * broad;
    color += r.rimScale.rgb * (t * t * (0.75 + 0.25 * N.y) * 1.15);
  }
  color += r.flashDissolve.rgb * (0.55 + 0.9 * grazing);
  if (dissolveEdge > 0.0) {
    vec3 hot = dot(r.rimScale.rgb, vec3(1)) > 0.0 ? r.rimScale.rgb / max(max(r.rimScale.r, max(r.rimScale.g, r.rimScale.b)), 1e-3) : vec3(0.8, 0.45, 0.22);
    color = mix(color, color * 0.15, saturate(dissolveEdge * 2.0)) + mix(hot, vec3(1), dissolveEdge * dissolveEdge * 0.5) * (dissolveEdge * dissolveEdge * 1.6);
  }
  if (F.stage.x > 0.0 && r.misc.w != 1u) {   // the ground outside the arena falls into shade and leads the eye inwards
    float outside = length(max(abs(vWorld.xz) - F.stage.xy - 0.6, vec2(0)));
    color *= mix(vec3(1), vec3(0.54, 0.61, 0.74), smoothstep(0.0, 6.0, outside));
  }
  float fog = 1.0 - exp(-F.fog.w * length(F.eyeTime.xyz - vWorld));
  color = mix(color, F.fog.rgb, fog);
  if (r.misc.w != 1u) {   // fog of war; the game itself fades fighters it hides
    bool whole = r.misc.z == 1u && vWorld.y > 0.08;   // a small prop is in the fog or out of it, never cut in half
    float rim, hidden = whole ? hiddenFromPlayer(vec3(r.row0.w, 1.0, r.row2.w), 1.0, rim) : hiddenFromPlayer(vWorld, 2.1, rim);
    if (whole) rim = 0.0;
    if (hidden > 0.0) {
      float t = F.eyeTime.w;
      float mist = valueNoise(vec3(vWorld.xz * 0.55 + vec2(t * 0.16, t * 0.07), t * 0.10)) * 0.65 + valueNoise(vec3(vWorld.xz * 1.4 - vec2(t * 0.12, -t * 0.09), t * 0.14)) * 0.35;
      vec3 veil = vec3(min(luma(color), 0.6)) * vec3(0.15, 0.175, 0.205) + vec3(0.015, 0.0185, 0.0235) * (0.25 + 2.2 * mist * mist);   // grey and flat, unlike a sun shadow
      color = mix(color, veil, hidden) + vec3(0.030, 0.040, 0.052) * (rim * (1.0 - smoothstep(0.15, 0.4, vWorld.y)));                    // a thin line shows where sight ends
    }
  }
  oColor = vec4(min(color, vec3(200.0)) * alpha, alpha);
}
