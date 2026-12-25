#pragma once
#include <cmath>
// Our own trigonometry. The standard library's may round the last digit differently on another processor, and two players'
// worlds must stay equal to the last bit. Sums, products, quotients and square roots are exact by the standard everywhere.
namespace vor {
namespace trig {
constexpr double kHalfPi = 1.5707963267948966;
inline double sine(double r) {            // |r| <= pi / 4
  const double s = r * r;
  return r * (1 + s * (-1. / 6 + s * (1. / 120 + s * (-1. / 5040 + s * (1. / 362880 + s * (-1. / 39916800 + s / 6227020800.))))));
}
inline double cosine(double r) {
  const double s = r * r;
  return 1 + s * (-1. / 2 + s * (1. / 24 + s * (-1. / 720 + s * (1. / 40320 + s * (-1. / 3628800 + s / 479001600.)))));
}
inline double quarter(double angle, int shift) {   // the sine of angle + shift quarter turns
  const double turns = std::floor(angle / kHalfPi + .5), r = angle - turns * kHalfPi;
  switch ((int(turns - 4 * std::floor(turns / 4)) + shift) & 3) {
    case 0: return sine(r);
    case 1: return cosine(r);
    case 2: return -sine(r);
    default: return -cosine(r);
  }
}
inline double arcTangent(double t) {      // 0 <= t <= 1
  constexpr double kEighth = .41421356237309503;                  // tan(pi / 8)
  const bool upper = t > kEighth;
  if (upper) t = (t - 1) / (t + 1);
  const double s = t * t;
  double sum = 0;
  for (int n = 25; n > 0; n -= 2) sum = 1. / n - s * sum;
  return t * sum + (upper ? kHalfPi / 2 : 0);
}
}
inline float sinOf(float a) { return float(trig::quarter(double(a), 0)); }
inline float cosOf(float a) { return float(trig::quarter(double(a), 1)); }
inline float atan2Of(float y, float x) {
  const double ay = std::fabs(double(y)), ax = std::fabs(double(x));
  double a = ax == 0 && ay == 0 ? 0 : ay <= ax ? trig::arcTangent(ay / ax) : trig::kHalfPi - trig::arcTangent(ax / ay);
  if (std::signbit(x)) a = 2 * trig::kHalfPi - a;
  return float(std::signbit(y) ? -a : a);
}
inline float asinOf(float v) {
  const double x = v > 1 ? 1 : v < -1 ? -1 : double(v);
  const float up = float(std::sqrt((1 - x) * (1 + x)));
  return atan2Of(float(x), up);
}
}
