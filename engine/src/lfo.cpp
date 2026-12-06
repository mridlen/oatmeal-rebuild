#include "lfo.h"
#include <cmath>
#include <cstring>
#include "x87.h"

namespace oatmeal {

using ld = long double;

namespace {

struct Tables {
  float t[4][32769];   // sine, saw, square, triangle
  Tables() {
    for (int i = 0; i < 32768; i++) {
      const ld fi = (ld)i;
      t[0][i] = float((x87sin((ld)3.14159274f * fi * (ld)6.10351562e-05f) + (ld)1.0f) * (ld)0.5f);
      t[1][i] = float((ld)3.05175781e-05f * fi);
      t[2][i] = float(i >> 14);
      t[3][i] = i < 16384 ? float(fi * (ld)6.10351562e-05f) : float((ld)1.0f - (ld)(i - 16384) * (ld)6.10351562e-05f);
    }
    for (auto& a : t) a[32768] = a[0];
  }
};
const Tables& tables() { static Tables T; return T; }

inline int R(Rand* r) { return r ? r->next() : 16384; }
inline uint32_t ftol32(ld v) { return uint32_t((uint64_t)(int64_t)v); }

}  // namespace

void Lfo::init(bool second, Rand* r) {
  second_ = second; phase_ = 0;
  r0_ = float((ld)R(r) * (ld)3.05175781e-05f);
  r1_ = float((ld)R(r) * (ld)3.05175781e-05f);
}

void Lfo::reset(const Patch* p, Rand* r) {
  if (p) {
    const ld v = (((ld)R(r) * (ld)6.10351562e-05f - (ld)1.0f) * (ld)p->f(0x2274) * (ld)0.5f + (ld)p->f(0x2270)) *
                     4294967296.0L + 0.5L;
    phase_ = ftol32(v);
  } else phase_ = 0;
  r0_ = float((ld)R(r) * (ld)3.05175781e-05f);
  r1_ = float((ld)R(r) * (ld)3.05175781e-05f);
}

long double Lfo::tick(const Patch& p, const LfoContext& c, int n, float x, float y, Rand* r) {
  // XY speed terms
  ld s = 0.0L;
  auto add = [&](int tgt) {
    for (int k = 0; k < 4; k++) {
      if (p.i(0x23b8 + 4 * k) == tgt) s += (ld)x * (ld)p.f(0x23a8 + 4 * k);
      if (p.i(0x23dc + 4 * k) == tgt) s += (ld)y * (ld)p.f(0x23cc + 4 * k);
    }
  };
  if (second_) add(9);
  add(8);
  const float sf = float(s);
  if (std::fabs(s) > (ld)0.01f) n = int((int64_t)(std::pow(2.0L, (ld)sf + (ld)sf) * (ld)n + 0.5L));
  double sp = p.f(second_ ? 0x2180 : 0x215c);
  if (p.i(second_ ? 0x2524 : 0x2520)) {
    if ((ld)sp * 3.0L < 2.0L) sp = double(1.0L / (ld)std::floor(double(1.0L / (ld)sp + 0.5L)));
    else sp = std::floor(sp + 0.5);
  }
  static const double K[15] = {0.2, 1.0 / 6, 0.25, 0.4, 1.0 / 3, 0.5, 0.8, 2.0 / 3, 1.0, 1.6, 4.0 / 3, 2.0, 3.2,
                               8.0 / 3, 4.0};
  const int unit = p.i(second_ ? 0x2174 : 0x2150);
  double period = sp;
  if (unit == 0) period = double((ld)c.sampleRate * (ld)sp * (ld)0.001);
  else if (unit == 1) period = double((ld)c.sampleRate * (ld)sp * (ld)0.01);
  else if (unit == 2) period = double((ld)c.sampleRate * (ld)sp);
  else if (unit >= 3 && unit <= 17) {
    ld q = (ld)sp * (ld)c.samplesPerQuarter;
    if (unit == 14) q = q + q; else if (unit != 11) q *= (ld)K[unit - 3];
    period = double(q);
  }
  const uint32_t inc = ftol32(4294967296.0L / (ld)period + 0.5L);
  const int shape = p.i(second_ ? 0x2178 : 0x2154);
  if (shape == 4 || shape == 5) {
    const uint32_t old = phase_;
    phase_ = old + inc * uint32_t(n);
    if (old > phase_) { r0_ = r1_; r1_ = float((ld)R(r) * (ld)3.05175781e-05f); }
    if (shape == 5) return r1_;
    return (ld)phase_ * (1.0L / 4294967296.0L) * ((ld)r1_ - (ld)r0_) + (ld)r0_;
  }
  if (shape == 6) {
    const unsigned char* T = p.data() + (second_ ? 0x1818 : 0x1018);
    auto at = [&](uint32_t k) { float v; std::memcpy(&v, T + 4 * k, 4); return (ld)v; };
    phase_ += inc * uint32_t(n);
    const uint32_t i = phase_ >> 23;
    return (at((i + 1) & 511) - at(i)) * ((ld)(phase_ & 0x7fffff) * (ld)1.1920929e-07f) + at(i);
  }
  if (shape < 0 || shape > 3) return 0.0L;
  const float* T = tables().t[shape];
  phase_ += inc * uint32_t(n);
  const uint32_t i = phase_ >> 17;
  return ((ld)T[i + 1] - (ld)T[i]) * ((ld)(phase_ & 0x1ffff) * (ld)7.62939453e-06f) + (ld)T[i];
}

}  // namespace oatmeal
