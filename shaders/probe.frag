#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
// Nothing but arithmetic, 256 times four multiplications and additions, to find out how fast the card is. See Renderer::Impl::probe.
layout(location = 0) out vec4 oColor;
void main() {
  vec4 a = gl_FragCoord.xyxy * 0.001, k = PC.pcA.xxxx;
  for (int i = 0; i < 256; ++i) a = a * k + a.yzwx;
  oColor = a;
}
