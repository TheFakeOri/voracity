// Shared by every shader. Must match the structs in src/render/impl.h.
#define PI 3.14159265359
#define MAX_LIGHTS 32
#define MAX_OCCLUDERS 64
#define MAX_SOUNDS 24
#define MAX_LAMPS 8
#define MAX_TWISTS 8
#define MAX_STILLS 6
#define SHAPE_DISC 0u
#define SHAPE_RING 1u
#define SHAPE_CONE 2u
#define SHAPE_LINE 3u
#define SHAPE_ARROW 4u
#define SHAPE_PICTURE 5u
#define SHAPE_BEAM 6u
#define SHAPE_ARC 7u
#define SHAPE_EYE 8u

struct Occluder { vec4 shape; vec4 more; };   // xy centre, z half x or radius, w half z or -1 for a circle; more: sin, cos, height, blocks sight
struct Light { vec4 posRadius; vec4 color; };
struct Lamp { vec4 at; vec4 reach; uvec4 walls; };   // xy where, zw which way; length, half its angle, strength, 1 = shows what is behind walls too; walls: xy one bit per occluder that can stand in its light, z how much brighter it makes things, as a float
layout(set = 0, binding = 0, std140) uniform Frame {
  mat4 vp[2];          // 0 camera, 1 sun shadow
  mat4 view;
  mat4 proj;
  mat4 invViewProj;
  mat4 shadowMat;      // world -> shadow uv + depth
  vec4 eyeTime;        // xyz eye, w time
  vec4 sunDir;         // xyz towards the sun, w shadow texel in metres
  vec4 sunColor;       // rgb, w 1 = shadow map is valid
  vec4 fog;            // rgb, w density
  vec4 screen;         // w, h, 1/w, 1/h
  vec4 params;         // ibl intensity, exposure, vignette, hurt
  vec4 envInfo;        // x specular mips - 1, y light count, z shadow map size, w how much of the slow second shows, see Environment::slow. Less than 0: how far another time has spread over it, see Environment::past
  vec4 sh[9];
  Light lights[MAX_LIGHTS];
  vec4 sky;            // rgb tint of the image-based light, w canopy shade
  vec4 stage;          // xy half size of the play area, z occluder count, w unused
  vec4 vision;         // xy eye on the ground, z fog of war strength, w unused
  Occluder occluders[MAX_OCCLUDERS];
  vec4 hearing;        // x strength of the hearing view, y sound count, z seconds since the last echo, w unused
  Light sounds[MAX_SOUNDS];   // posRadius: where and how big; color.w: seed of the shape
  vec4 cover;          // xy world -> uCover, z height of the lake, w 1 = uCover is there
  vec4 air;            // x mist, y sunlight seen in the air
  vec4 window;         // w, h, 1/w, 1/h of the finished picture; the scene in it is drawn at the size in `screen`
  uvec4 sight;         // xy the occluders that block sight, one bit each
  vec4 detail;         // x effort for sun shadows 0..2, y steps through the air, z directions and w steps of the ambient occlusion
  Lamp lamps[MAX_LAMPS];
  vec4 dark;           // x how dark it is where no lamp shines, y this close around the eye it isn't, z lamp count, w unused
  vec4 lens;           // the picture of a camera: x how much of its look, y its light is on, z disturbance, w unused
  vec4 page;           // x 1 = the world is a flat page, see page.frag; yz world -> uWalls, w metres its distances reach
  vec4 maw;            // the safe area: xy middle, z radius; w how much of its edge is there
  mat4 lastVp;         // the camera of the picture in uLast
  vec4 mirror;         // x how many looks a reflection may take, 0 = there is no last picture to find it in; yzw where in the picture and how far around the present is still seen, see Environment::present
  vec4 veil;           // the square that uVeil shows: xy its middle, z half its side, 0 = it isn't there, w half the diagonal of one of its texels
  vec4 mind;           // x how mad whoever looks has become, y how much of a trance it is, z a blow that fades, w how much may move, see Environment::mad
  vec4 mindAt;         // xy where in the picture whoever did that is, z 1 = it is known, w how many twists there are
  vec4 stills[MAX_STILLS];    // where the picture stays as it is: xy the middle, z how far it reaches in heights of the picture, 0 = there is none
  vec4 twists[MAX_TWISTS];    // places of the picture that are wound up: xy the middle, z how far it reaches in heights of the picture, w radians
  vec4 bent;           // x how far the interface is out of shape, y a wrench that goes through it, z the columns each piece is drawn with, w unused, see ui.vert
} F;

struct InstanceRec {
  vec4 row0, row1, row2;   // 3x4 model matrix
  vec4 tint;
  vec4 flashDissolve;      // w above 0: how far it has dissolved, below 0: thins out where it hides the player
  vec4 rimScale;           // rgb rim, w local units -> metres
  uvec4 misc;              // first joint row, light mask, kind (see below), what scales the emissive light as a float
  uvec4 near;              // one bit per occluder: xy those that may hide some of it from the player, zw those that may shade it from its lights
};
#define KIND(r) ((r).misc.z & 3u)              // 1 character, 2 swaying leaves
#define SMALL(r) (((r).misc.z & 4u) != 0u)     // a small prop
#define IN_HAND(r) (((r).misc.z & 8u) != 0u)   // held up to the camera
#define DYE(r) (((r).misc.z >> 8) & 0xFFFFu)    // a colour for its clothes and metal, 5 6 5 bits, 0 = none
#define THROUGH(r) (((r).misc.z & 16u) != 0u)  // an outline that walls don't cover
layout(set = 0, binding = 1, std430) readonly buffer Instances { InstanceRec inst[]; };
layout(set = 0, binding = 2, std430) readonly buffer Joints { vec4 jointRows[]; };
layout(set = 0, binding = 3) uniform sampler2DShadow uShadow;
layout(set = 0, binding = 4) uniform samplerCube uEnv;
layout(set = 0, binding = 5) uniform sampler2D uBrdf;
layout(set = 0, binding = 6) uniform sampler2D uAo;
layout(set = 0, binding = 7) uniform sampler2D uDepth;
layout(set = 0, binding = 13) uniform sampler2D uPictures;   // icons and effect pictures, colour multiplied by opacity

layout(set = 0, binding = 14) uniform sampler2D uCover;      // the ground seen from above: moss, water, mist, open sky
layout(set = 0, binding = 15) uniform sampler2D uMoss;
layout(set = 0, binding = 16) uniform sampler2D uMossNormal;
layout(set = 0, binding = 17) uniform sampler2D uRipple;     // slope of small waves, b their height
layout(set = 0, binding = 18) uniform sampler2D uGlass;      // coloured panes seen from the sun: tint, and a their depth

layout(set = 0, binding = 25) uniform sampler2D uVeil;       // where the fog of war is settled, see veil.frag
layout(set = 0, binding = 26) uniform sampler2D uNoise;      // chance numbers, see valueNoise

layout(push_constant) uniform Push { vec4 pcA; vec4 pcB; uvec4 pcU; } PC;

// A picture out of uPictures: `at` runs 0..1 across it, `rect` is its place there and `size` how many screen pixels it covers.
// Stays clear of the neighbours at every level of detail.
vec4 picture(vec4 rect, vec2 at, vec2 size) {
  vec2 texels = (rect.zw - rect.xy) * vec2(textureSize(uPictures, 0));
  float lod = clamp(log2(max(texels.x / max(size.x, 1e-3), texels.y / max(size.y, 1e-3))), 0.0, 5.0);
  vec2 inset = min(vec2(0.5 * exp2(ceil(lod))) / max(texels, vec2(1e-3)), vec2(0.5));
  return textureLod(uPictures, mix(rect.xy, rect.zw, clamp(at, inset, 1.0 - inset)), lod);
}
float saturate(float x) { return clamp(x, 0.0, 1.0); }
vec3 saturate(vec3 x) { return clamp(x, vec3(0), vec3(1)); }
float luma(vec3 c) { return dot(c, vec3(0.2126, 0.7152, 0.0722)); }

float hash31(vec3 p) {
  p = fract(p * 0.1031);
  p += dot(p, p.zyx + 31.32);
  return fract((p.x + p.y) * p.z);
}
// Soft noise with a value at every whole place. One look at a picture does it: every layer lies elsewhere in it, and its green holds the layer above
// (after Inigo Quilez). Working out the eight corners by hand took a weak graphics card about a hundred steps.
float valueNoise(vec3 p) {
  vec3 i = floor(p), f = p - i;
  f = f * f * (3.0 - 2.0 * f);
  vec2 two = textureLod(uNoise, (mod(i.xy + vec2(37.0, 17.0) * i.z, 256.0) + f.xy + 0.5) / 256.0, 0.0).rg;
  return mix(two.x, two.y, f.z);
}
// 0..1 pattern the dissolve threshold sweeps through.
float dissolveNoise(vec3 p) {
  float n = valueNoise(p * 5.0) * 0.62 + valueNoise(p * 11.0 + 3.7) * 0.27 + valueNoise(p * 23.0 + 9.1) * 0.11;
  return saturate((n - 0.18) / 0.64);
}
// How solid a thing that must not hide the player is here: it thins out around the line from the eye to the player's chest.
float solidBefore(vec3 p) {
  vec3 chest = vec3(F.vision.x, 1.0, F.vision.y), d = chest - F.eyeTime.xyz;
  float len = length(d), along = dot(p - F.eyeTime.xyz, d) / len;
  float r = length(p - F.eyeTime.xyz - d * (along / len));
  return mix(1.0, 0.2 + 0.8 * smoothstep(0.8, 1.9, r), smoothstep(0.3, 0.8, len - along));
}
vec3 worldFromDepth(vec2 uv, float depth) {
  vec4 h = F.invViewProj * vec4(uv * 2.0 - 1.0, depth, 1.0);
  return h.xyz / h.w;
}
vec4 coverAt(vec2 p) { return textureLod(uCover, p * F.cover.xy + 0.5, 0.0); }
// Slope of moving water, from three sets of waves that run apart.
vec2 ripples(vec2 p, float strength) {
  float t = F.eyeTime.w;
  vec2 s = texture(uRipple, p * 0.085 + t * vec2(0.010, 0.006)).rg + texture(uRipple, p.yx * 0.21 - t * vec2(0.013, 0.021)).rg * 0.8 + texture(uRipple, p * 0.53 + t * vec2(-0.031, 0.024)).rg * 0.5;
  return (s - 1.15) * strength;
}
float viewDepth(float depth) { return F.proj[3][2] / (depth + F.proj[2][2]); } // positive metres in front of the eye

// The sunlit dust of air.frag without its march, for the level that goes without: rgb is light added, a how much of what lies behind is lost.
vec4 haze(vec3 p) {
  if (F.air.y <= 0.0) return vec4(0);
  vec3 d = p - F.eyeTime.xyz;
  float len = length(d);
  d /= len;
  len = min(len, 70.0);
  float from = F.eyeTime.y > 8.0 && d.y < -1e-3 ? min((8.0 - F.eyeTime.y) / d.y, len) : 0.0;
  float k = 1.1225 - 0.7 * dot(d, F.sunDir.xyz), phase = (0.4 + 0.5265 / (k * sqrt(k))) / (4.0 * PI);
  float gone = 1.0 - exp(-F.air.y * 0.022 * (len - from));
  return vec4((F.sunColor.rgb * phase * 0.62 * F.sunColor.w + F.sh[0].rgb * F.sky.rgb * F.params.x * 0.105) * gone, gone);
}

// How much of the line a -> b on the ground is cut by an occluder, 0..1 with a soft edge that widens with distance. `at` is where, 0..1.
// An occluder that contains a or b is ignored, so nothing hides or shades itself.
float cutBy(Occluder o, vec2 a, vec2 b, float soft, float spread, out float at) {
  at = 0.0;
  vec2 d = b - a, rel = o.shape.xy - a;
  float len = length(d);
  if (len < 1e-3) return 0.0;
  vec2 u = d / len, n = vec2(-u.y, u.x);
  float t = dot(rel, u), side = abs(dot(rel, n)), wide, deep;
  if (o.shape.w < 0.0) {
    wide = o.shape.z;
    if (dot(rel, rel) < wide * wide) return 0.0;
    deep = sqrt(max(wide * wide - side * side, 0.0));
  } else {
    vec2 z = o.more.xy, x = vec2(z.y, -z.x);
    if (abs(dot(rel, x)) < o.shape.z && abs(dot(rel, z)) < o.shape.w) return 0.0;
    wide = abs(dot(n, x)) * o.shape.z + abs(dot(n, z)) * o.shape.w;
    deep = min(o.shape.z / max(abs(dot(u, x)), 1e-3), o.shape.w / max(abs(dot(u, z)), 1e-3));
  }
  if (t <= 0.0) return 0.0;
  at = saturate(t / len);
  float s = soft + spread * max(len - t, 0.0);
  return smoothstep(-s, s, wide - side) * smoothstep(-0.25, 0.0, len - t - deep);
}

// 0..1, how much of the light of a lamp arrives at this spot.
float lampLight(int i, vec2 p) {
  Lamp l = F.lamps[i];
  vec2 to = p - l.at.xy;
  float d = length(to);
  if (d > l.reach.x * 1.05) return 0.0;
  float off = d > 0.05 ? acos(clamp(dot(to, l.at.zw) / d, -1.0, 1.0)) : 0.0;
  float light = l.reach.z * (1.0 - smoothstep(l.reach.x * 0.78, l.reach.x * 1.05, d)) * (1.0 - smoothstep(l.reach.y - 0.09, l.reach.y + 0.05, off));
  if (light <= 0.0) return 0.0;
  float at;
  for (int word = 0; word < 2; ++word) for (uint mask = l.walls[word]; mask != 0u; mask &= mask - 1u) light *= 1.0 - cutBy(F.occluders[word * 32 + findLSB(mask)], l.at.xy, p, 0.04, 0.03, at);
  return light;
}
// 1 where a tall wall stands between the player and this point. `edge` is how much the point lies on the open border of the hidden area.
// `near` has the bits of the occluders that can matter; F.sight has all of them.
// Whatever stands within `own` times the size of a pillar is taken as part of it and stays clear with it.
float hiddenFromPlayer(vec3 p, float own, uvec2 near, out float edge) {
  float seen = 1.0, at, clear = 1.0;
  edge = 0.0;
  if (F.vision.z <= 0.0) return 0.0;
  if (near == uvec2(0)) return 0.0;
  float settled = 0.5;
  if (F.veil.z > 0.0) {
    vec2 at = (p.xz - F.veil.xy) / F.veil.z * 0.5 + 0.5;
    if (all(greaterThan(at, vec2(0.0))) && all(lessThan(at, vec2(1.0)))) settled = textureLod(uVeil, at, 0.0).r;
    if (settled < 0.25) return 0.0;
  }
  // Nobody can walk outside the arena, so there is nothing to hide there.
  float inside = F.stage.x > 0.0 ? 1.0 - smoothstep(0.2, p.y > 0.08 ? 0.6 : 1.6, length(max(abs(p.xz) - F.stage.xy, vec2(0)))) : 1.0;
  if (inside <= 0.0) return 0.0;
  bool sure = inside >= 1.0 && F.dark.z < 0.5;      // then one wall that hides it all is enough
  if (sure && settled > 0.75 && p.y <= 0.08) return F.vision.z;
  vec2 d = p.xz - F.vision.xy;
  float len = max(length(d), 1e-3);
  vec2 u = d / len;
  for (int word = 0; word < 2; ++word) for (uint mask = near[word]; mask != 0u; mask &= mask - 1u) {
    Occluder o = F.occluders[word * 32 + findLSB(mask)];
    float reach = max(o.shape.z, o.shape.w), away = distance(p.xz, o.shape.xy);
    clear *= smoothstep(reach * 1.5, reach * 1.5 + 0.8, away);
    vec2 rel = o.shape.xy - F.vision.xy;
    float t = dot(rel, u);
    if (t <= 0.0 || t > len + 0.25 || abs(rel.x * u.y - rel.y * u.x) > (o.shape.w < 0.0 ? reach : length(o.shape.zw)) + 0.051 + 0.035 * len) continue;   // most are nowhere near the line: cutBy would say 0
    float apart = p.y > 0.08 ? smoothstep(reach * own * 0.85, reach * own * 1.15, away) : 1.0;   // a pillar's own stone, plinth included, stays clear
    if (apart > 0.0) seen *= 1.0 - apart * cutBy(o, F.vision.xy, p.xz, 0.05, 0.035, at);
    if (sure && seen <= 0.0) return F.vision.z;
  }
  float hidden = (1.0 - seen) * inside;
  if (hidden > 0.0) for (int i = 0; i < int(F.dark.z); ++i) if (F.lamps[i].reach.w > 0.5) hidden *= 1.0 - lampLight(i, p.xz);
  edge = hidden * (1.0 - hidden) * 4.0 * clear * inside * F.vision.z;
  return hidden * F.vision.z;
}
