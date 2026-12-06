#include "effects.h"
#include <cmath>
#include <algorithm>
#include <cstring>
#include "dist_tables.h"
#include "x87.h"

namespace oatmeal {
using ld = long double;

void Eq::reset() {
  std::memset(s_, 0, sizeof s_);
  const uint32_t d = 0x26901d7d; std::memcpy(&denorm_, &d, 4);
  tail_ = -1;
}

bool Eq::process(const Patch& p, int sr, float* L, float* R, int n, bool signal) {
  if (!signal && tail_ < 0) return false;
  tail_ -= n;
  int b = 0;
  while (b < 5 && p.i(0x243c + 4 * b) == 0) b++;
  if (b == 5) return signal;
  denorm_ = float((ld)denorm_ * (ld)-1.0f);
  for (b = 0; b < 5; b++) {
    const int type = p.i(0x243c + 4 * b);
    if (type == 0) continue;
    const float A = float(std::pow(10.0L, (ld)p.f(0x2414 + 4 * b) * (ld)0.025f));
    const float invA = float(1.0L / (ld)A);
    const float Q = p.f(0x2428 + 4 * b);
    ld w = (ld)3.14159274f * (ld)p.f(0x2400 + 4 * b);
    w = (w + w) / (ld)sr;
    const float wmax = float((ld)3.14159274f * (ld)0.98f);
    if (w > (ld)wmax) w = wmax;
    const float S = float(x87sin(w)), C = float(x87cos(w));
    const float alpha = float((ld)S / ((ld)Q + (ld)Q));
    const ld B = std::sqrt((ld)A) / (ld)Q;
    ld a0, b1, b0; float a1, a2, b2;
    if (type == 1) {
      const ld aA = (ld)alpha * (ld)A; const float aAf = float(aA);
      b0 = aA + 1.0L;
      const float m2C = float((ld)C * (ld)-2.0f); b1 = m2C; a1 = m2C;
      b2 = float(1.0L - (ld)aAf);
      const ld aI = (ld)alpha * (ld)invA; const float aIf = float(aI);
      a0 = aI + 1.0L;
      a2 = float(1.0L - (ld)aIf);
    } else if (type == 2) {
      const float Ap1 = float((ld)A + 1.0L), Am1 = float((ld)A - 1.0L);
      const float Am1C = float(((ld)A - 1.0L) * (ld)C);
      const float t20 = float((ld)Ap1 - (ld)Am1C);
      const ld BS = B * (ld)S; const float BSf = float(BS);
      b0 = (BS + (ld)t20) * (ld)A;
      const float Ap1C = float((ld)Ap1 * (ld)C);
      b1 = ((ld)Am1 - (ld)Ap1C) * (ld)A; b1 = b1 + b1;
      b2 = float(((ld)t20 - (ld)BSf) * (ld)A);
      a0 = (ld)BSf + (ld)Am1C + (ld)Ap1;
      a1 = float(((ld)Ap1C + (ld)Am1) * (ld)-2.0f);
      a2 = float(((ld)Am1C + (ld)Ap1) - (ld)BSf);
    } else {
      const float Am1 = float((ld)A - 1.0L);
      const float Am1C = float(((ld)A - 1.0L) * (ld)C);
      const float BSf = float(B * (ld)S);
      const float Ap1 = float((ld)A + 1.0L);
      b0 = ((ld)BSf + (ld)Am1C + (ld)Ap1) * (ld)A;
      const ld Ap1Cl = (ld)Ap1 * (ld)C; const float Ap1C = float(Ap1Cl);
      b1 = (Ap1Cl + (ld)Am1) * (ld)A * (ld)-2.0f;
      b2 = float((((ld)Am1C + (ld)Ap1) - (ld)BSf) * (ld)A);
      const float t20 = float((ld)Ap1 - (ld)Am1C);
      a0 = (ld)BSf + (ld)t20;
      const ld t = (ld)Am1 - (ld)Ap1C; a1 = float(t + t);
      a2 = float((ld)t20 - (ld)BSf);
    }
    const float inv = float(1.0L / a0);
    const float B0 = float((ld)inv * b0), B1 = float((ld)inv * b1), B2 = float((ld)inv * (ld)b2);
    const float A1 = float(-((ld)a1 * (ld)inv)), A2 = float(-((ld)a2 * (ld)inv));
    float* s = s_[b];
    for (int i = 0; i < n; i++) {
      for (int c = 0; c < 2; c++) {
        float* io = c ? &R[i] : &L[i];
        float* st = s + 2 * c;
        const ld x = c ? (ld)*io - (ld)denorm_ : (ld)denorm_ + (ld)*io;
        const ld y = (ld)B0 * x + (ld)st[0];
        st[0] = float(((ld)A1 * y + x * (ld)B1) + (ld)st[1]);
        st[1] = float((ld)A2 * y + x * (ld)B2);
        *io = float(y);
      }
    }
  }
  for (int i = 0; i < n; i++)
    if (std::fabs(L[i]) > 9.99999972e-10f || std::fabs(R[i]) > 9.99999972e-10f) {
      tail_ = int((int64_t)((ld)sr * (ld)0.05 + 0.5L));
      return true;
    }
  return false;
}

// ---------------------------------------------------------------- chorus
namespace {
inline int32_t ftolI(ld x) { return int32_t((int64_t)x); }
struct ChorusTables {
  float shape[3][0x8001];   // 0x1008d330 (mode 1 / default), 0x100cd368 (mode 2), 0x100ad360 (mode 3)
  float tanhT[0x1002];      // 0x100ef4f8: tanh((i / 2048 - 1) * 8), i = 0..4096 (+1 pad)
  ChorusTables() {   // 100026f0, 10007230
    const ld pi = (ld)3.14159274f, half = (ld)0.5f;
    for (int k = 0; k < 0x8000; k++) {
      const ld x = (ld)k * (ld)3.05175781e-05f;
      const ld sn = x87sin((ld)pi * x + (ld)pi * x);
      shape[0][k] = float(((ld)1.0f + sn) * half);
      const ld x2 = x * x, x4 = x2 * x2, x8 = x4 * x4, x16 = x8 * x8;
      shape[1][k] = float(x87sin((x16 + x) * pi * half));
      const ld w = (x + sn * (ld)0.699999988f) * pi;
      shape[2][k] = float((x87sin(w + w) + (ld)1.0f) * half);
    }
    for (int m = 0; m < 3; m++) shape[m][0x8000] = shape[m][0];
    for (int i = 0; i <= 0x1000; i++) tanhT[i] = float(std::tanh((ld)((ld)i * (ld)0.00048828125f - (ld)1.0f) * (ld)8.0f));
    tanhT[0x1001] = 0.f;
  }
};
const ChorusTables& CT() { static const ChorusTables t; return t; }
const ld kTwo32 = 4294967296.0L, kTwo17 = 131072.0L, kTwoM17 = 1.0L / 131072.0L;
const float kHpA = 0.999000013f;
const float kHpB = float((ld)0.999000013f * 2.0L - 1.0L);   // 0x100ad34c
// feedback write (10002f45): 10 * tanh-table(clamped u * 8), u = x * 0.1
inline float softClip(ld x) {
  const ld u = x * (ld)0.100000001f;
  const ld idx = (std::fabs((ld)8.0f + u) - std::fabs(u - (ld)8.0f)) * (ld)128.0f + (ld)2048.0f;
  const int32_t k = ftolI(idx); const ld f = idx - (ld)k;
  const float* T = CT().tanhT;
  return float(((1.0L - f) * (ld)T[k] + f * (ld)T[k + 1]) * (ld)10.0f);
}
inline ld readLin(const float* b, ld pos) {   // pos >= 0; 32768-sample ring
  const int32_t k = ftolI(pos); const ld f = pos - (ld)k;
  return (1.0L - f) * (ld)b[k & 0x7fff] + f * (ld)b[(k + 1) & 0x7fff];
}
inline ld readFix(const float* b, uint32_t e) {   // 15.17 fixed position
  const ld f = (ld)(e & 0x1ffff) * (ld)7.62939453e-06f;
  const uint32_t k = e >> 17;
  return (1.0L - f) * (ld)b[k] + f * (ld)b[(k + 1) & 0x7fff];
}
}  // namespace

void Chorus::reset(const Patch* p, int sr, Rand* rnd, bool storeSpeed) {
  phase_ = 0; wp_ = 0; hold_ = 0; silent_ = true;
  prevL_ = hpL_ = prevR_ = hpR_ = 0.f;
  std::memset(bufL_, 0, sizeof bufL_); std::memset(bufR_, 0, sizeof bufR_);
  float d0 = 0.f, range = 0.f, spd = 0.f;
  if (p) {
    if (storeSpeed) speed_ = p->f(0x21a4);
    const float fsr = float(sr);
    d0 = float((ld)fsr * (ld)p->f(0x21a8) * (ld)0.00100000005f);
    if (d0 > 32766.f) d0 = 32766.f;
    ld d1 = ((ld)p->f(0x21ac) + (ld)p->f(0x21a8)) * (ld)fsr * (ld)0.00100000005f;
    if (d1 > (ld)32766.f) d1 = 32766.f;
    spd = float((ld)p->f(0x21a4) * (ld)8190.f / (ld)fsr);
    if (spd > 8190.f) spd = 8190.f;
    range = float(d1 - (ld)d0);
  }
  auto R = [&]() { return rnd ? rnd->next() : 0; };
  for (int v = 0; v < 16; v++) {
    d_[0][v] = uint32_t(ftolI((ld)R() * (ld)range * (ld)3.05175781e-05f + (ld)d0 + 0.5L)) << 17;
    d_[1][v] = uint32_t(ftolI((ld)R() * (ld)range * (ld)3.05175781e-05f + (ld)d0 + 0.5L)) << 17;
    inc_[0][v] = uint32_t(ftolI((ld)(R() - 0x4000) * (ld)spd * (ld)8.0f + 0.5L));
    inc_[1][v] = uint32_t(ftolI((ld)(R() - 0x4000) * (ld)spd * (ld)8.0f + 0.5L));
  }
}

bool Chorus::process(const Patch& p, int sr, float* L, float* R, int n, bool signal, Rand* rnd) {
  const uint32_t inc = uint32_t(ftolI((ld)p.f(0x21a4) / (ld)sr * kTwo32 + 0.5L));
  const int mode = p.i(0x2198);
  if (mode == 0) { phase_ += inc * uint32_t(n); return signal; }
  if (silent_) {
    if (!signal) { phase_ += inc * uint32_t(n); return false; }
    hold_ = 0x8000; silent_ = false;
  } else if (signal) { hold_ = 0x8000; silent_ = false; }
  int N = p.i(0x21a0); if (N < 1) N = 1; else if (N > 16) N = 16;
  const float mix = p.f(0x21b0);
  const float g = float(1.0L / std::sqrt((ld)N));
  const float fbk = p.f(0x21b4);
  const float fb3 = float((ld)fbk * (ld)fbk * (ld)fbk);
  const int st = p.i(0x219c);
  const ld fsr = (ld)sr;
  auto rnd15 = [&]() { return rnd ? rnd->next() : 0; };
  auto writeBoth = [&](float* b, ld x) { b[wp_] = softClip(x); };
  auto advance = [&]() { if (++wp_ >= 0x8000) wp_ = 0; };
  auto hp = [&](ld acc, float& prev, float& h) {
    h = float((acc - (ld)prev) * (ld)kHpA + (ld)kHpB * (ld)h); prev = float(acc);
  };
  if (mode < 4) {
    float d0 = float(fsr * (ld)p.f(0x21a8) * (ld)0.00100000005f);
    if (d0 > 32766.f) d0 = 32766.f;
    ld d1 = ((ld)p.f(0x21ac) + (ld)p.f(0x21a8)) * fsr * (ld)0.00100000005f;
    if (d1 > (ld)32766.f) d1 = 32766.f;
    const float range = float(d1 - (ld)d0);
    const float* T = CT().shape[mode == 2 ? 1 : mode == 3 ? 2 : 0];
    auto lfo = [&](uint32_t ph) {
      const uint32_t i = ph >> 17;
      return (((ld)T[i + 1] - (ld)T[i]) * (ld)(int32_t)(ph & 0x1ffff) * (ld)7.62939453e-06f + (ld)T[i]) * (ld)range;
    };
    uint32_t offA[16], offB[16];
    if (st <= 0) {
      for (int v = 0; v < N; v++) { const ld q = (ld)v / (ld)N; offB[v] = uint32_t(ftolI(kTwo32 * q * q + 0.5L)); }
    } else {
      const ld twoN = (ld)(2 * N);
      for (int v = 0; v < N; v++) {
        const int ja = st == 1 ? v : 2 * v, jb = st == 1 ? v + N : 2 * v + 1;
        const ld qa = (ld)ja / twoN, qb = (ld)jb / twoN;
        offA[v] = uint32_t(ftolI(kTwo32 * qa * qa + 0.5L));
        offB[v] = uint32_t(ftolI(kTwo32 * qb * qb + 0.5L));
      }
    }
    for (int i = 0; i < n; i++) {
      const float inL = L[i], inR = R[i];
      const ld base = (ld)wp_ - (ld)d0;
      if (st <= 0) {
        const ld m = ((ld)inR + (ld)inL) * (ld)0.5f;
        ld acc = 0;
        for (int v = 0; v < N; v++) acc = acc + readLin(bufL_, base - lfo(offB[v] + phase_) + (ld)65536.0f);
        const ld x = (ld)g * acc;
        L[i] = float((x - (ld)inL) * (ld)mix + (ld)inL);
        R[i] = float((x - (ld)inR) * (ld)mix + (ld)inR);
        phase_ += inc; advance();
        hp(acc, prevL_, hpL_);
        writeBoth(bufR_, m + (ld)hpL_ * (ld)fb3 * (ld)g);
        bufL_[wp_] = bufR_[wp_];
      } else {
        ld accL = 0, accR = 0;
        for (int v = 0; v < N; v++) {
          accL = accL + readLin(bufL_, base - lfo(offA[v] + phase_) + (ld)65536.0f);
          accR = accR + readLin(bufR_, base - lfo(offB[v] + phase_) + (ld)65536.0f);
        }
        L[i] = float((accL * (ld)g - (ld)inL) * (ld)mix + (ld)inL);
        R[i] = float(((ld)g * accR - (ld)inR) * (ld)mix + (ld)inR);
        phase_ += inc; advance();
        hp(accL, prevL_, hpL_); hp(accR, prevR_, hpR_);
        writeBoth(bufL_, (ld)hpL_ * (ld)fb3 * (ld)g + (ld)inL);
        writeBoth(bufR_, (ld)inR + (ld)hpR_ * (ld)fb3 * (ld)g);
      }
    }
  } else {
    float d0 = float(fsr * (ld)p.f(0x21a8) * (ld)0.00100000005f);
    if (d0 >= 32766.f) d0 = 32766.f; else if (d0 < 2.f) d0 = 2.f;
    ld d1 = ((ld)p.f(0x21ac) + (ld)p.f(0x21a8)) * fsr * (ld)0.00100000005f;
    if (d1 > (ld)32766.f) d1 = 32766.f; else if (d1 < (ld)2.0f) d1 = 2.0f;
    const uint32_t dmin = uint32_t(ftolI((ld)d0 + 0.5L)) << 17, dmax = uint32_t(ftolI(d1 + 0.5L)) << 17;
    float spd = float((ld)p.f(0x21a4) * (ld)8190.f / fsr);
    if (spd > 8190.f) spd = 8190.f;
    auto reroll = [&]() {
      for (int v = 0; v < 16; v++) {
        inc_[0][v] = uint32_t(ftolI((ld)(rnd15() - 0x4000) * (ld)spd * (ld)8.0f + 0.5L));
        inc_[1][v] = uint32_t(ftolI((ld)(rnd15() - 0x4000) * (ld)spd * (ld)8.0f + 0.5L));
      }
    };
    if (p.f(0x21a4) != speed_) { speed_ = p.f(0x21a4); reroll(); }
    const uint32_t phase0 = phase_;
    auto walk = [&](uint32_t& d, uint32_t& in) {
      d += in;
      auto draw = [&]() { return uint32_t(ftolI((ld)(rnd15() + 1) * (ld)spd * kTwo17 * (ld)3.05175781e-05f + (ld)0.5f)); };
      if (d < dmin) { d = dmin; in = draw(); }
      else if (d > dmax) { d = dmax; in = uint32_t(0u - draw()); }
    };
    uint32_t P = wp_ << 17;
    for (int i = 0; i < n; i++, P += 0x20000) {
      const float inL = L[i], inR = R[i];
      if (st <= 0) {
        const float m = float(((ld)inR + (ld)inL) * (ld)0.5f);
        float acc = 0.f;
        for (int v = 0; v < N; v++) { walk(d_[0][v], inc_[0][v]); acc = float(readFix(bufL_, P - d_[0][v]) + (ld)acc); }
        const ld x = (ld)acc * (ld)g;
        L[i] = float((x - (ld)inL) * (ld)mix + (ld)inL);
        R[i] = float((x - (ld)inR) * (ld)mix + (ld)inR);
        hp(acc, prevL_, hpL_);
        advance();
        writeBoth(bufR_, (ld)hpL_ * (ld)fb3 + (ld)m);
        bufL_[wp_] = bufR_[wp_];
      } else {
        float accL = 0.f, accR = 0.f;
        for (int v = 0; v < N; v++) {
          if (st == 1) {
            walk(d_[0][v], inc_[0][v]); accL = float(readFix(bufL_, P - d_[0][v]) + (ld)accL);
            walk(d_[1][v], inc_[1][v]); accR = float(readFix(bufR_, P - d_[1][v]) + (ld)accR);
          } else {
            walk(d_[0][v], inc_[0][v]);
            accL = float(readFix(bufL_, P - d_[0][v]) + (ld)accL);
            accR = float(readFix(bufR_, d_[0][v] - dmax + P - 1u) + (ld)accR);
          }
        }
        L[i] = float(((ld)accL * (ld)g - (ld)inL) * (ld)mix + (ld)inL);
        R[i] = float(((ld)accR * (ld)g - (ld)inR) * (ld)mix + (ld)inR);
        hp(accL, prevL_, hpL_); hp(accR, prevR_, hpR_);
        advance();
        writeBoth(bufL_, (ld)hpL_ * (ld)fb3 * (ld)g + (ld)inL);
        writeBoth(bufR_, (ld)hpR_ * (ld)fb3 * (ld)g + (ld)inR);
      }
      phase_ += inc;
    }
    if (phase0 > phase_) reroll();
  }
  for (int i = 0; i < n; i++)
    if (std::fabs(L[i]) > 9.99999972e-10f || std::fabs(R[i]) > 9.99999972e-10f) { hold_ = 0x8000; silent_ = false; return true; }
  hold_ -= n;
  if (hold_ <= 0) silent_ = true;
  return false;
}

// ---------------------------------------------------------------- delay
namespace {
struct DelayWindow {   // 10004410: 1 - ((cos(k pi / 512) + 1) / 2)^32, k = 0..2047 (+ wrap)
  float w[0x802];
  DelayWindow() {
    for (int k = 0; k < 0x800; k++) {
      ld c = (x87cos((ld)k * (ld)3.14159274f * (ld)0.001953125f) + (ld)1.0f) * (ld)0.5f;
      c = c * c; c = c * c; c = c * c; c = c * c;
      w[k] = float((ld)1.0f - c * c);
    }
    w[0x800] = w[0]; w[0x801] = 0.f;
  }
};
const float* DW() { static const DelayWindow t; return t.w; }
inline ld window(int rp, float inv) {   // 10004a2b: x = rp / (len - 1), idx = (|x| - |x - 1| + 1) * 1024
  const ld x = (ld)rp * (ld)inv;
  const ld idx = ((std::fabs(x) - std::fabs(x - (ld)1.0f)) + (ld)1.0f) * (ld)1024.0f;
  const int32_t k = ftolI(idx); const ld f = idx - (ld)k;
  const float* W = DW();
  return (1.0L - f) * (ld)W[k] + f * (ld)W[k + 1];
}
const float kTiny = 1.0e-15f;   // 0x1007bde8
inline float clipWrite(ld x) {   // 10004bb3: like the chorus clip, but (T1 - T0) * f + T0, then + 1e-15
  const ld u = x * (ld)0.100000001f;
  const ld idx = (std::fabs((ld)8.0f + u) - std::fabs(u - (ld)8.0f)) * (ld)128.0f + (ld)2048.0f;
  const int32_t k = ftolI(idx);
  const float* T = CT().tanhT;
  return float((((ld)T[k + 1] - (ld)T[k]) * (idx - (ld)k) + (ld)T[k]) * (ld)10.0f + (ld)kTiny);
}
inline float onePoleA(float x, int sr) {   // ((sin w + cos w) - 1) / cos w * 0.5, w = 2 pi (x^3 10980 + 20) / sr
  const ld w0 = ((ld)x * (ld)x * (ld)x * (ld)10980.0f + (ld)20.0f) * (ld)3.14159274f;
  const ld w = (w0 + w0) / (ld)sr;
  const ld c = x87cos(w);
  return float(((x87sin(w) + c) - (ld)1.0f) / c * (ld)0.5f);
}
}  // namespace

void Delay::reset() {
  silent_ = true; count_ = 0;
  rp_[0] = rp_[1] = 0;
  for (int c = 0; c < 2; c++) { lpIn_[c] = lp_[c] = hpIn_[c] = hp_[c] = 0.f; std::fill(buf_[c].begin(), buf_[c].end(), 0.f); }
  angle_ = 0.f;
}

bool Delay::process(const Patch& p, int sr, double spq, float* L, float* R, int n, bool signal) {
  if (p.i(0x21b8) == 0) return signal;
  if (silent_ && !signal) return false;
  double unit;
  switch (p.i(0x21bc)) {
    case 0: unit = double((ld)sr * (ld)0.001); break;
    case 1: unit = double((ld)sr * (ld)0.01); break;
    case 2: unit = double(sr); break;
    case 3: unit = double((ld)spq * (ld)0.2); break;
    case 4: unit = double((ld)spq * (ld)(1.0 / 6.0)); break;
    case 5: unit = double((ld)spq * (ld)0.25); break;
    case 6: unit = double((ld)spq * (ld)0.4); break;
    case 7: unit = double((ld)spq * (ld)(1.0 / 3.0)); break;
    case 8: unit = double((ld)spq * (ld)0.5); break;
    case 9: unit = double((ld)spq * (ld)0.8); break;
    case 10: unit = double((ld)spq * (ld)(2.0 / 3.0)); break;
    case 11: unit = spq; break;
    case 12: unit = double((ld)spq * (ld)1.6); break;
    case 13: unit = double((ld)spq * (ld)(4.0 / 3.0)); break;
    case 14: unit = double((ld)spq + (ld)spq); break;
    default: unit = 1.0;
  }
  double lenL = p.f(0x21d4), lenR = p.f(0x21dc);
  if (p.i(0x21c0)) { lenL = std::floor(lenL + 0.5); lenR = std::floor(lenR + 0.5); }
  int nl[2] = {ftolI((ld)lenL * (ld)unit + 0.5L), ftolI((ld)lenR * (ld)unit + 0.5L)};
  for (int c = 0; c < 2; c++) {
    if (nl[c] < 2) nl[c] = 2; else if (nl[c] > 0x142ff8) nl[c] = 0x142ff8;
    if (nl[c] != len_[c]) { len_[c] = nl[c]; rp_[c] = 0; buf_[c].assign(size_t(nl[c]), 0.f); }
  }
  const float ang = p.f(0x21d0), fbL = p.f(0x21d8), fbR = p.f(0x21e0);
  const bool turning = ang != angle_;
  float step = 0.f;
  ld CR;
  float cL, msR, sL;
  auto rot = [&](ld a) {
    const ld c = x87cos(a), s = x87sin(a);
    cL = float(c * (ld)fbL); msR = float(-(s * (ld)fbR)); sL = float(s * (ld)fbL); CR = c * (ld)fbR;
  };
  if (turning) { rot((ld)angle_); step = float(((ld)ang - (ld)angle_) / (ld)n); } else rot((ld)ang);
  const float twoP = float((ld)p.f(0x21cc) + (ld)p.f(0x21cc));
  const float inGL = float((ld)2.0f - (ld)twoP);
  const float dry = p.f(0x21ec), wet = p.f(0x21f0);
  const float a = onePoleA(p.f(0x21e4), sr);
  const float b = float((ld)1.0f - (ld)onePoleA(p.f(0x21e8), sr));
  for (int c = 0; c < 2; c++) if (rp_[c] >= len_[c] || rp_[c] < 0) rp_[c] = 0;
  const int revL = p.i(0x21c4), revR = p.i(0x21c8);
  const float invL = float(1.0L / (ld)(len_[0] - 1)), invR = float(1.0L / (ld)(len_[1] - 1));
  if (len_[0] == len_[1]) rp_[1] = rp_[0];
  const float k1 = float((ld)1.0f - ((ld)a + (ld)a)), k2 = float(((ld)b + (ld)b) - (ld)1.0f);
  float* bL = buf_[0].data(); float* bR = buf_[1].data();
  for (int i = 0; i < n; i++) {
    const float inL = L[i]; const ld inR = R[i];
    float dL = revL == 2 ? float(window(rp_[0], invL) * (ld)bL[len_[0] - rp_[0] - 1]) : bL[rp_[0]];
    ld dR = revR == 2 ? window(rp_[1], invR) * (ld)bR[len_[1] - rp_[1] - 1] : (ld)bR[rp_[1]];
    // one-pole lowpass then highpass per side (state +0x20.. +0x3c)
    { const ld t = ((ld)dL + (ld)lpIn_[0]) * (ld)a; lpIn_[0] = dL;
      lp_[0] = float(t + (ld)k1 * (ld)lp_[0] + (ld)kTiny);
      const ld u = ((ld)lp_[0] - (ld)hpIn_[0]) * (ld)b; hpIn_[0] = lp_[0];
      hp_[0] = float(u + (ld)k2 * (ld)hp_[0] + (ld)kTiny); dL = hp_[0]; }
    ld zR;
    { const ld t = (dR + (ld)lpIn_[1]) * (ld)a;
      lp_[1] = float(t + (ld)k1 * (ld)lp_[1] + (ld)kTiny); lpIn_[1] = float(dR);
      const ld u = ((ld)lp_[1] - (ld)hpIn_[1]) * (ld)b; hpIn_[1] = lp_[1];
      zR = u + (ld)k2 * (ld)hp_[1] + (ld)kTiny; hp_[1] = float(zR); }
    bL[rp_[0]] = clipWrite(((ld)inL * (ld)inGL + zR * (ld)msR) + (ld)dL * (ld)cL);
    bR[rp_[1]] = clipWrite((inR * (ld)twoP + zR * CR) + (ld)dL * (ld)sL);
    if (revL == 1) dL = float(window(rp_[0], invL) * (ld)bL[len_[0] - rp_[0] - 1]);
    if (revR == 1) zR = window(rp_[1], invR) * (ld)bR[len_[1] - rp_[1] - 1];
    L[i] = float((ld)dL * (ld)wet + (ld)inL * (ld)dry);
    R[i] = float(zR * (ld)wet + inR * (ld)dry);
    if (++rp_[0] >= len_[0]) rp_[0] = 0;
    if (++rp_[1] >= len_[1]) rp_[1] = 0;
    if (turning) { const ld na = (ld)step + (ld)angle_; angle_ = float(na); rot(na); }
  }
  angle_ = ang;
  for (int i = 0; i < n; i++)
    if (std::fabs(L[i]) > 9.99999972e-10f || std::fabs(R[i]) > 9.99999972e-10f) { count_ = 0; silent_ = false; return true; }
  count_ += n;
  if (count_ >= len_[0] + len_[1]) silent_ = true;
  return false;
}

// ---------------------------------------------------------------- reverb
namespace {
const float kLineK[8] = {1.03f, 0.92f, 0.73f, 0.638f, 1.0689f, 0.883f, 0.747f, 0.677f};
const int kTapL[4][8] = {{7, 79, 103, 137, 241, 349, 379, 421}, {8, 86, 112, 149, 262, 380, 413, 458},
                         {14, 158, 206, 274, 482, 698, 758, 842}, {15, 172, 224, 298, 525, 760, 825, 916}};
const int kTapR[4][8] = {{17, 29, 67, 151, 179, 229, 277, 307}, {19, 32, 73, 164, 195, 249, 301, 334},
                         {34, 58, 132, 302, 358, 458, 554, 614}, {37, 63, 146, 329, 390, 499, 603, 668}};
const float kGainL[8] = {0.48482826352119446f, -0.35969245433807373f, -0.3163194954395294f, 0.253082811832428f,
                         -0.5070154666900635f, -0.315412700176239f, 0.14677593111991882f, -0.3055502474308014f};
const float kGainR[8] = {0.060517288744449615f, -0.24290181696414948f, -0.34840449690818787f, -0.4278887212276459f,
                         0.0746360719203949f, -0.4004347622394562f, 0.5158452391624451f, 0.4481596350669861f};
}  // namespace

void Reverb::reset() {
  dn_ = 9.99999996e-13f;   // 0x2b8cbccc
  silent_ = false; count_ = 0; pdW_ = pdR_ = 0;
  for (int j = 0; j < 8; j++) {
    pos_[j] = 0; lpIn_[j] = lp_[j] = hpIn_[j] = hp_[j] = apX_[j] = apY_[j] = 0.f;
    std::fill(line_[j].begin(), line_[j].end(), 0.f);
  }
  erPos_ = 0; std::memset(er_, 0, sizeof er_);
  for (auto& b : pd_) std::fill(b.begin(), b.end(), 0.f);
}

bool Reverb::process(const Patch& p, int sr, float* L, float* R, int n, bool signal) {
  if (p.i(0x21f4) == 0) return signal;
  if (!signal && silent_) return false;
  const float S = float((ld)sr * (ld)p.f(0x21f8) * (ld)0.00100000005f);
  dn_ = float((ld)dn_ * (ld)-1.0f);
  if (std::fabs((ld)S - (ld)size_) > (ld)0.100000001f) {
    size_ = S;
    for (int j = 0; j < 8; j++) {
      const ld x = (ld)S * (ld)kLineK[j];
      const int32_t k = ftolI(x);
      ld f = x - (ld)k;
      if (f < (ld)0.100000001f) f = (ld)0.100000001f; else if (f > (ld)1.10000002f) f = (ld)1.10000002f;
      apC_[j] = float(((ld)1.0f - f) / (f + (ld)1.0f));
      len_[j] = k < 2 ? 2 : k; pos_[j] = 0;
      line_[j].assign(size_t(len_[j]), 0.f);
    }
  }
  const int P = ftolI((ld)sr * 0.5L + 4.5L);
  if (P != pdLen_ || pd_[0].empty()) {
    pdLen_ = P; for (auto& b : pd_) b.assign(size_t(P), 0.f);
    pdW_ = pdR_ = 0;
  }
  const float pd = p.f(0x2220);
  pdW_ = ftolI(std::fabs((ld)pd) * (ld)sr * (ld)0.001 + 0.5L) + pdR_;
  while (pdW_ >= P) pdW_ -= pdLen_;
  while (pdW_ < 0) pdW_ += pdLen_;
  const bool pdWet = pd > 0.100000001f, pdDry = pd < -0.100000001f;
  float g[8];
  const float srF = float(sr);
  if (p.f(0x21fc) < 30.0f) {
    const float inv = float(1.0L / ((ld)srF * (ld)p.f(0x21fc)));
    for (int j = 0; j < 8; j++) g[j] = float(std::pow(10.0L, (ld)len_[j] * (ld)inv * (ld)-3.0f));
  } else for (int j = 0; j < 8; j++) g[j] = 1.f;
  const float cr = float(x87cos((ld)p.f(0x221c))), sr_ = float(x87sin((ld)p.f(0x221c)));
  const float dry = p.f(0x2208), wet = p.f(0x220c);
  const float lim = float((ld)3.14159274f * (ld)0.99000001f);
  float a, b;
  { ld w = ((ld)p.f(0x2200) * (ld)16980.0f + (ld)20.0f) * (ld)3.14159274f; w = (w + w) / (ld)srF;
    if (!(w <= (ld)lim)) w = lim;
    const float c = float(x87cos(w));
    a = float(((x87sin(w) + (ld)c) - (ld)1.0f) / (ld)c * (ld)0.5f); }
  { const ld h = (ld)p.f(0x2204); ld w = ((h * h * h) * (ld)10980.0f + (ld)20.0f) * (ld)3.14159274f; w = (w + w) / (ld)srF;
    if (!(w <= (ld)lim)) w = lim;
    const float c = float(x87cos(w));
    b = float((ld)1.0f - ((x87sin(w) + (ld)c) - (ld)1.0f) / (ld)c * (ld)0.5f); }
  // feedback matrix (1002d851; c1 stays 80-bit, the other sines / cosines are floats)
  const float s1 = float(x87sin((ld)p.f(0x2210)));
  const ld c1 = x87cos((ld)p.f(0x2210)), s2 = x87sin((ld)p.f(0x2214)), s3 = x87sin((ld)p.f(0x2218));
  const float c2 = float(x87cos((ld)p.f(0x2214))), c3 = float(x87cos((ld)p.f(0x2218)));
  const ld S1 = s1, C2 = c2, C3 = c3;
  const ld c2c1 = C2 * c1;
  const float M90 = float(c2c1 * c1), M94 = float(-(c2c1 * S1));
  const ld s2c1 = s2 * c1;
  const float M98 = float(-s2c1);
  const ld s3s2 = s3 * s2;
  const ld Pq = C3 * S1 - s3s2 * c1;
  const float Pf = float(Pq);
  const float MA0 = float(Pq * C2 - C2 * s2 * c1 * S1);
  const ld Q = C3 * c1 + s3s2 * S1;
  const float MA4 = float((s2 * S1 * S1 + Q) * C2);
  const float T = float(s3 * C2);
  const float MA8 = float(s2 * s2 * S1 - (ld)T * C2);
  const float MAC = float(s2c1);
  const ld c2c2 = C2 * C2;
  const float Rf = float(-((ld)Pf * s2) - c2c2 * c1 * S1);
  const float Uf = float(C3 * s2);
  const ld V = s3 * S1 + (ld)Uf * c1;
  const float Vf = float(V);
  const float MB0 = float(V * C3 + (ld)Rf * s3);
  const float Wf = float(c2c2 * S1 * S1 - Q * s2);
  const ld X = s3 * c1 - (ld)Uf * S1;
  const float MB4 = float(C3 * X + (ld)Wf * s3);
  const float Yf = float((s3 + S1) * C2 * s2);
  const float MB8 = float(C3 * C3 * C2 + (ld)Yf * s3);
  const float MBC = float((ld)T * c1);
  const float MC0 = float((ld)Rf * C3 - (ld)Vf * s3);
  const float MC4 = float((ld)Wf * C3 - X * s3);
  const float MC8 = float(((ld)Yf - (ld)T) * C3);
  const float MCC = float(C3 * C2 * c1);
  const int set = sr < 0xb3e2 ? 0 : sr < 0x10a04 ? 1 : sr < 0x167c4 ? 2 : 3;
  const int* tapL = kTapL[set]; const int* tapR = kTapR[set];
  const float erMix = p.f(0x2224), erDry = float((ld)1.0f - (ld)erMix);
  const ld k1 = (ld)1.0f - ((ld)a + (ld)a);
  const float k2 = float(((ld)b + (ld)b) - (ld)1.0f);
  const ld DN = dn_, TINY = (ld)kTiny;
  // one line: read, lowpass, highpass, fractional allpass; returns the 80-bit highpass output (lpOrder: dn before lpIn)
  auto runLine = [&](int j, bool dnFirst) -> ld {
    const float d = line_[j][pos_[j]];
    const ld sum = dnFirst ? ((ld)d + DN) + (ld)lpIn_[j] : ((ld)d + (ld)lpIn_[j]) + DN;
    lp_[j] = float(sum * (ld)a + k1 * (ld)lp_[j]);
    lpIn_[j] = d;
    const ld h = (((ld)lp_[j] + DN) - (ld)hpIn_[j]) * (ld)b + (ld)k2 * (ld)hp_[j];
    hpIn_[j] = lp_[j];
    hp_[j] = float(h);
    apY_[j] = float(((h + DN) - (ld)apY_[j]) * (ld)apC_[j] + (ld)apX_[j]);
    apX_[j] = float(h);
    return h;
  };
  for (int i = 0; i < n; i++) {
    ld inL = (ld)L[i] + DN;
    float inR = float(DN + (ld)R[i]);
    ld accL = (ld)erDry * inL, accR = (ld)inR * (ld)erDry;
    for (int t = 0; t < 8; t++) {
      accL += (ld)er_[0][(erPos_ - tapL[t]) & 0x3ff] * (ld)kGainL[t] * (ld)erMix;
      accR += (ld)er_[1][(erPos_ - tapR[t]) & 0x3ff] * (ld)kGainR[t] * (ld)erMix;
    }
    er_[0][erPos_] = float(inL); er_[1][erPos_] = inR;
    if (++erPos_ >= 0x400) erPos_ = 0;
    // lines 0..3
    ld v = runLine(0, false) * (ld)g[0];
    float S34 = float((ld)M98 * v + accL), S38 = float((ld)s1 * v + TINY), S28 = float((ld)M90 * v + TINY);
    ld Xa = (ld)M94 * v + TINY;
    v = runLine(1, false) * (ld)g[1];
    S34 = float((ld)MA8 * v + (ld)S34); S38 = float((ld)MAC * v + (ld)S38); S28 = float((ld)MA0 * v + (ld)S28);
    Xa = (ld)MA4 * v + Xa;
    v = runLine(2, false) * (ld)g[2];
    S34 = float((ld)MB8 * v + (ld)S34); S38 = float((ld)MBC * v + (ld)S38); S28 = float((ld)MB0 * v + (ld)S28);
    Xa = (ld)MB4 * v + Xa;
    ld h = runLine(3, true);
    float wL = float((((ld)apY_[0] + (ld)apY_[1]) + (ld)apY_[2]) + (ld)apY_[3]);
    v = h * (ld)g[3];
    S34 = float((ld)MC8 * v + (ld)S34); S38 = float((ld)MCC * v + (ld)S38); S28 = float((ld)MC0 * v + (ld)S28);
    const float S68 = float((ld)MC4 * v + Xa);
    // lines 4..7
    v = runLine(4, false) * (ld)g[4];
    const float v4f = float(v);
    float T18 = float(v * (ld)MC0 + TINY), T44 = float((ld)v4f * (ld)M90 + TINY);
    ld Racc = (ld)v4f * (ld)MA0 + accR;
    ld Z = (ld)v4f * (ld)MB0 + TINY;
    v = runLine(5, true) * (ld)g[5];
    T18 = float((ld)MC4 * v + (ld)T18); T44 = float((ld)M94 * v + (ld)T44);
    float U1c = float((ld)MA4 * v + Racc);
    Z = v * (ld)MB4 + Z;
    v = runLine(6, false) * (ld)g[6];
    T18 = float((ld)MC8 * v + (ld)T18); T44 = float((ld)M98 * v + (ld)T44); U1c = float((ld)MA8 * v + (ld)U1c);
    Z = v * (ld)MB8 + Z;
    h = runLine(7, false);
    float wR = float((((ld)apY_[4] + (ld)apY_[5]) + (ld)apY_[6]) + (ld)apY_[7]);
    v = h * (ld)g[7];
    T18 = float((ld)MCC * v + (ld)T18); T44 = float((ld)s1 * v + (ld)T44); U1c = float((ld)MAC * v + (ld)U1c);
    Z = v * (ld)MBC + Z;
    const ld CR = cr, SR = sr_;
    line_[0][pos_[0]] = float(((ld)S34 * CR - (ld)T44 * SR) + TINY);
    line_[1][pos_[1]] = float(((ld)S38 * CR + (ld)U1c * SR) - TINY);
    line_[2][pos_[2]] = float((SR * Z + (ld)S28 * CR) - TINY);
    line_[3][pos_[3]] = float(((ld)S68 * CR - (ld)T18 * SR) - TINY);
    line_[4][pos_[4]] = float(((ld)S68 * SR + (ld)T18 * CR) + TINY);
    line_[5][pos_[5]] = float(((ld)T44 * CR + (ld)S34 * SR) + TINY);
    line_[6][pos_[6]] = float(((ld)U1c * CR - (ld)S38 * SR) - TINY);
    line_[7][pos_[7]] = float((Z * CR - (ld)S28 * SR) - TINY);
    if (pdWet || pdDry) {
      if (pdWet) { pd_[0][pdW_] = wL; pd_[1][pdW_] = wR; wL = pd_[0][pdR_]; wR = pd_[1][pdR_]; }
      else { pd_[0][pdW_] = float(inL); pd_[1][pdW_] = inR; inL = pd_[0][pdR_]; inR = pd_[1][pdR_]; }
      if (++pdW_ >= P) pdW_ = 0;
      if (++pdR_ >= P) pdR_ = 0;
    }
    L[i] = float((ld)wL * (ld)wet + inL * (ld)dry);
    R[i] = float((ld)wR * (ld)wet + (ld)inR * (ld)dry);
    for (int j = 0; j < 8; j++) if (++pos_[j] >= len_[j]) pos_[j] = 0;
  }
  if (n > 0 && signal) { count_ = 0; silent_ = false; return true; }
  for (int i = 0; i < n; i++)
    if (std::fabs(L[i]) > 9.99999994e-09f || std::fabs(R[i]) > 9.99999994e-09f) { count_ = 0; silent_ = false; return true; }
  count_ += n;
  const ld thr = std::fabs((ld)pd) * (ld)sr * (ld)0.00100000005f + (ld)(len_[4] << 2);
  if (thr <= (ld)count_) silent_ = true;
  return false;
}

// ---------------------------------------------------------------- distortion
namespace {
struct DistTables {   // 1002e690 (K = float(ln 2), 0x102d93fc)
  float th[0x803];    // 0x102d53c0: tanh((i - 1024) / 128)
  float gz[0x803];    // 0x102d73e8: 2 exp(-exp((2 - i/128) / K) K) - 1
  float sn[0x803];    // 0x102d33a0: sin(i pi / 1024)
  DistTables() {
    const float K = float(0.693147180559945309417L);
    const float inv = float(1.0L / (ld)K);
    const ld log2e = 1.44269504088896340736L;
    for (int i = 0; i <= 0x800; i++) {
      th[i] = float(std::tanh((ld)(i - 0x400) * (ld)0.0078125f));
      const ld x = (ld)0.0078125f * (ld)i;
      const ld e1 = std::exp2(((ld)2.0f - x) * (ld)inv * log2e);
      const ld e2 = std::exp2(-(e1 * (ld)K) * log2e);
      gz[i] = float((e2 + e2) - (ld)1.0f);
      sn[i] = float(x87sin((ld)i * (ld)3.14159274f * (ld)0.0009765625f));
    }
    th[0x801] = th[0x802] = gz[0x801] = gz[0x802] = sn[0x801] = sn[0x802] = 0.f;
  }
};
const DistTables& DT() { static const DistTables t; return t; }
inline const float* F(const uint32_t* u) { return reinterpret_cast<const float*>(u); }
inline ld lerpT(const float* T, ld idx) {
  const int32_t k = ftolI(idx); const ld f = idx - (ld)k;
  return ((ld)1.0f - f) * (ld)T[k] + f * (ld)T[k + 1];
}
inline ld clipD(int type, ld v) {
  switch (type) {
    case 1: return (std::fabs((ld)1.0f + v) - std::fabs(v - (ld)1.0f)) * (ld)0.5f;
    case 2: return lerpT(DT().th, (std::fabs((ld)8.0f + v) - std::fabs(v - (ld)8.0f)) * (ld)64.0f + (ld)1024.0f);
    case 3: {
      const ld idx = v * (ld)2048.0f;
      const int32_t k = ftolI(idx) - (idx < 0.0L ? 1 : 0);
      const ld f = idx - (ld)k; const int kk = k & 0x7ff;
      const float* T = DT().sn;
      return ((ld)1.0f - f) * (ld)T[kk] + f * (ld)T[kk + 1];
    }
    default: return lerpT(DT().gz, ((std::fabs((ld)2.0f + v) - std::fabs(v - (ld)14.0f)) + (ld)16.0f) * (ld)64.0f);
  }
}
}  // namespace

void Distortion::reset() {
  first_ = true; idx_ = 0;
  std::memset(ring_, 0, sizeof ring_);
}

void Distortion::process(const Patch& p, int sr, float* L, float* R, int n, const float* cc, float X, float Y, bool global) {
  const int type = p.i(0x233c);
  if (type <= 0) return;
  ld a = 0.0L, b = 0.0L, c = 0.0L;   // XY / CC slots targeting 7 (limit)
  for (int k = 0; k < 4; k++) {
    if (p.i(0x23b8 + 4 * k) == 7) a += (ld)p.f(0x23a8 + 4 * k);
    if (p.i(0x23dc + 4 * k) == 7) b += (ld)p.f(0x23cc + 4 * k);
    for (int m = 0; m < 6; m++)
      if (p.i(0x2780 + 0x24 * m + 4 * k) == 7) c += (ld)p.f(0x2770 + 0x24 * m + 4 * k) * (ld)(cc ? cc[m] : 0.f);
  }
  const float mod = float(((a * (ld)X + b * (ld)Y) + c) * (ld)30.0f);
  const float lim = float((ld)p.f(0x2344) - (ld)mod);
  const float pre = float(std::pow(10.0L, ((ld)p.f(0x2348) - (ld)lim) * (ld)0.0500000007f));
  ld post = std::pow(10.0L, (((ld)lim + (ld)p.f(0x234c)) + (ld)mod) * (ld)0.0500000007f);
  if (p.i(0x2340) == 3 && !global) post = 1.0L;
  if (first_) { first_ = false; pre_ = pre; post_ = float(post); }
  const ld inv = 1.0L / (ld)n;
  const float dPre = float(((ld)pre - (ld)pre_) * inv), dPost = float((post - (ld)post_) * inv);
  const int os = p.i(0x2350);
  const int set = sr < 0xb3e2 ? 0 : sr < 0x10a04 ? 1 : sr < 0x167c4 ? 2 : 3;
  const int P = os == 3 ? 8 : os == 2 ? 4 : os == 1 ? 2 : 1, T = 32 / P;
  const float* up = F(os == 3 ? distfir::up8[set] : os == 2 ? distfir::up4[set] : distfir::up2[set]);
  const float* dec = F(os == 3 ? distfir::dec8[set] : os == 2 ? distfir::dec4[set] : distfir::dec2[set]);
  const bool st = R != nullptr;
  float* inL = ring_[0]; float* inR = ring_[1];
  float* oL = st ? ring_[2] : ring_[1]; float* oR = ring_[3];
  if (!st) { inL = ring_[0]; oL = ring_[2]; }   // mono: +0x14 in, +0x114 out
  for (int i = 0; i < n; i++) {
    pre_ = float((ld)dPre + (ld)pre_);
    const ld postLd = (ld)dPost + (ld)post_;   // types 2-4 at 1x keep this 80-bit sum (fst) for the L / mono side
    post_ = float(postLd);
    if (P == 1) {
      L[i] = float(clipD(type, (ld)L[i] * (ld)pre_) * (type == 1 ? (ld)post_ : postLd));
      if (st) {   // the R branch rounds the clip input (types 1, 3) or the clip output (2, 4) to float
        const ld r = (ld)R[i] * (ld)pre_;
        R[i] = float((type == 1 || type == 3 ? clipD(type, (ld)float(r)) : (ld)float(clipD(type, r))) * (ld)post_);
      }
      continue;
    }
    const int i0 = idx_;
    inL[i0] = float((ld)L[i] * (ld)pre_ * (ld)P);   // zero-stuffing gain = factor (x2 as fadd st0,st)
    if (st) inR[i0] = float((ld)R[i] * (ld)pre_ * (ld)P);
    for (int k = 0; k < P; k++) {
      const float* tb = up + k * T;
      ld sL = 0.0L, sR = 0.0L;
      for (int t = 0; t < T; t++) {
        const int pos = (i0 - P * t) & 31;
        sL += (ld)inL[pos] * (ld)tb[t];
        if (st) sR += (ld)inR[pos] * (ld)tb[t];
      }
      const int o = (i0 + k) & 31;
      oL[o] = float(clipD(type, sL));
      if (st) oR[o] = float(clipD(type, (ld)float(sR)));
    }
    const int last = (i0 + P - 1) & 31;
    ld dL = 0.0L, dR = 0.0L;
    for (int t = 0; t < 32; t++) {
      const int pos = (last - t) & 31;
      dL += (ld)oL[pos] * (ld)dec[t];
      if (st) dR += (ld)oR[pos] * (ld)dec[t];
    }
    idx_ = (i0 + P) & 31;
    L[i] = float(dL * (ld)post_);
    if (st) R[i] = float(dR * (ld)post_);
  }
}

void Effects::process(const Patch& p, float* L, float* R, int n, bool signal, const float* cc, float X, float Y) {
  if (signal && p.i(0x233c) != 0 && (p.i(0x2340) == 0 || p.i(0x2340) == 3)) dist_.process(p, sr_, L, R, n, cc, X, Y, true);
  signal = chorus_.process(p, sr_, L, R, n, signal, rand_);
  signal = delay_.process(p, sr_, spq_, L, R, n, signal);
  signal = reverb_.process(p, sr_, L, R, n, signal);
  signal = eq_.process(p, sr_, L, R, n, signal);
  const float g = p.outputGain();
  if (signal) for (int i = 0; i < n; i++) { L[i] = L[i] * g; R[i] = R[i] * g; }
  else for (int i = 0; i < n; i++) L[i] = R[i] = 0.f;
}

}  // namespace oatmeal
