#version 460
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 oColor;
const float PI = 3.14159265359;
void main() {
  float ndv = max(vUv.x, 1e-3), rough = max(vUv.y, 0.03), a = rough * rough, a2 = a * a;
  vec3 V = vec3(sqrt(1.0 - ndv * ndv), 0.0, ndv);
  vec2 sum = vec2(0);
  const uint COUNT = 256u;
  for (uint i = 0u; i < COUNT; ++i) {
    float u = (float(i) + 0.5) / float(COUNT), v = float(bitfieldReverse(i)) * 2.3283064365386963e-10;
    float ct = sqrt((1.0 - u) / (1.0 + (a2 - 1.0) * u)), st = sqrt(1.0 - ct * ct);
    vec3 h = vec3(st * cos(2.0 * PI * v), st * sin(2.0 * PI * v), ct);
    float vdh = max(dot(V, h), 0.0);
    float ndl = 2.0 * vdh * h.z - V.z;
    if (ndl <= 0.0) continue;
    float gv = ndl * sqrt(ndv * ndv * (1.0 - a2) + a2), gl = ndv * sqrt(ndl * ndl * (1.0 - a2) + a2);
    float vis = 2.0 * ndl * vdh / (max(gv + gl, 1e-5) * max(h.z, 1e-4));
    float fc = pow(1.0 - vdh, 5.0);
    sum += vec2((1.0 - fc) * vis, fc * vis);
  }
  oColor = vec4(sum / float(COUNT), 0.0, 1.0);
}
