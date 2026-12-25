#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
// Half-resolution march from the top of the air down to the ground: sunlight between the shadows, mist on the water, glow around the lamps.
// rgb is light added, a how much of what lies behind is lost.
layout(location = 0) out vec4 oAir;
const float TOP = 8.0;

void main() {
  int STEPS = int(F.detail.y);
  vec2 uv = (floor(gl_FragCoord.xy) * 2.0 + 1.5) * F.screen.zw;
  float depth = textureLod(uDepth, uv, 0.0).r;
  vec3 eye = F.eyeTime.xyz, p = worldFromDepth(uv, depth), d = p - eye;
  float len = length(d);
  d /= len;
  if (d.y < -1e-3) len = min(len, (F.cover.z - eye.y) / d.y);   // mist lies on the water, not below it
  len = min(len, 70.0);
  float from = eye.y > TOP && d.y < -1e-3 ? min((TOP - eye.y) / d.y, len) : 0.0;
  float grain = fract(52.9829189 * fract(dot(floor(gl_FragCoord.xy), vec2(0.06711056, 0.00583715))));
  float t = F.eyeTime.w;
  float c = dot(d, F.sunDir.xyz), g = 0.35;
  float phase = mix(1.0, (1.0 - g * g) / pow(1.0 + g * g - 2.0 * g * c, 1.5), 0.6) / (4.0 * PI);
  vec3 sun = F.sunColor.rgb * phase, sky = F.sh[0].rgb * F.sky.rgb * F.params.x * 0.30;
  vec3 light = vec3(0);
  float left = 1.0, last = from;
  for (int i = 0; i < STEPS; ++i) {
    float u = (float(i) + grain) / float(STEPS), next = (float(i) + 1.0) / float(STEPS);
    float at = mix(from, len, 1.0 - (1.0 - u) * (1.0 - u)), end = mix(from, len, 1.0 - (1.0 - next) * (1.0 - next));
    vec3 q = eye + d * at;
    float low = max(q.y - F.cover.z, 0.0);
    vec4 m = F.cover.w > 0.5 ? coverAt(q.xz) : vec4(0, 0, 0.2, 1);
    float drift = texture(uRipple, q.xz * 0.045 + vec2(t * 0.006, t * 0.003)).b * 0.6 + texture(uRipple, q.xz * 0.11 - vec2(t * 0.009, -t * 0.005)).b * 0.4;
    float mist = F.air.x * m.b * exp(-low * 1.5) * smoothstep(0.30, 0.72, drift) * 0.55;
    float dust = F.air.y * 0.022 * (0.6 + 0.8 * drift);
    float lit = 1.0;
    if (F.sunColor.w > 0.5) { vec4 s = F.shadowMat * vec4(q, 1.0); if (all(lessThan(abs(s.xy * 2.0 - 1.0), vec2(1.0))) && s.z < 1.0) lit = textureLod(uShadow, s.xyz, 0.0); }
    float step_ = end - last, density = mist + dust;
    last = end;
    float gone = 1.0 - exp(-density * step_);
    light += left * gone * (sun * lit * (0.35 + 0.65 * dust / max(density, 1e-5)) + sky * mix(0.35, 1.0, mist / max(density, 1e-5)));
    left *= 1.0 - gone;
  }
  // Lamps: the light they spread along the view, in closed form.
  for (int i = 0; i < int(F.envInfo.y); ++i) {
    vec4 s = F.lights[i].posRadius;
    vec3 o = eye - s.xyz;
    float b = dot(o, d), h2 = dot(o, o) - b * b + 0.06;
    if (h2 > s.w * s.w * 0.25) continue;
    float h = sqrt(h2), glow = (atan((len + b) / h) - atan(b / h)) / h;
    light += F.lights[i].color.rgb * glow * (0.0022 * F.air.y + 0.004 * F.air.x) * smoothstep(0.25, 0.0, h2 / (s.w * s.w));
  }
  float edge, hidden = hiddenFromPlayer(vec3(p.x, 0.0, p.z), 1.0, F.sight.xy, edge);
  oAir = vec4(light * (1.0 - 0.75 * hidden), 1.0 - left);
}
