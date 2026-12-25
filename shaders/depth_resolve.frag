#version 460
// One sample per pixel is enough for occlusion, decals and particles; averaging depths would invent surfaces.
layout(set = 1, binding = 0) uniform sampler2DMS uMs;
void main() { gl_FragDepth = texelFetch(uMs, ivec2(gl_FragCoord.xy), 0).r; }
