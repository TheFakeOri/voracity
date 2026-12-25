struct TexXf { vec4 m; vec4 o; };  // 2x2 matrix; offset.xy, uv set, present
layout(set = 1, binding = 0, std140) uniform Material {
  vec4 baseColor;
  vec4 emissive;       // rgb, w normal scale
  vec4 mr;             // metallic, roughness, occlusion strength, alpha cutoff
  uvec4 flags;         // x alpha mode (0 opaque, 1 mask, 2 blend), y unlit, z double sided
  TexXf tex[5];        // base, metal-rough, normal, occlusion, emissive
} M;
layout(set = 1, binding = 1) uniform sampler2D uBase;
layout(set = 1, binding = 2) uniform sampler2D uMetalRough;
layout(set = 1, binding = 3) uniform sampler2D uNormal;
layout(set = 1, binding = 4) uniform sampler2D uOcclusion;
layout(set = 1, binding = 5) uniform sampler2D uEmissive;
vec2 uvFor(int i, vec4 uv) {
  vec2 t = M.tex[i].o.z > 0.5 ? uv.zw : uv.xy;
  return vec2(dot(M.tex[i].m.xy, t), dot(M.tex[i].m.zw, t)) + M.tex[i].o.xy;
}
