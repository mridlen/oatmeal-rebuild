#include "noise.h"
#include <cmath>
#include "patch.h"

namespace oatmeal {

using ld = long double;
static const float kRandScale = 6.103515625e-05f;   // 2^-14
static const float kPi = 3.14159274101257324f;      // float(pi) as stored at 0x1007bf58

void Noise::glideTo(float hz, uint32_t samples) {
  target_ = hz;
  if (samples < 0x41) { glideCount_ = 0; gliding_ = false; freq_ = hz; step_ = 0; return; }
  gliding_ = true;
  glideCount_ = int32_t(samples);
  step_ = float(((ld)hz - (ld)freq_) / (ld)(float)samples);
}

void Noise::render(const Patch& p, Rand& rng, int sr, float* out, int n,
                   float pitchMul, float aftertouch, float ampFactor, float resMod) {
  if (n <= 0) return;
  float amp = float((ld)ampFactor * (ld)p.noiseAmp());
  const float nat = p.noiseAftertouch();
  if (nat > 0.01f) amp = float(std::pow(10.0L, ((ld)aftertouch - 1.0L) * (ld)nat * (ld)0.05f) * (ld)amp);
  else if (nat < -0.01f) amp = float(std::pow(10.0L, (ld)aftertouch * (ld)nat * (ld)0.05f) * (ld)amp);

  if (gliding_) {
    if (glideCount_ > n) { glideCount_ -= n; freq_ = float((ld)n * (ld)step_ + (ld)freq_); }
    else { glideCount_ = 0; step_ = 0; gliding_ = false; freq_ = target_; }
  }

  const float res = p.noiseResonance();
  if (!(res > 0.f)) {   // white
    for (int i = 0; i < n; i++) out[i] = float(((ld)rng.next() * (ld)kRandScale - 1.0L) * (ld)amp);
    return;
  }
  for (int i = 0; i < n; i++) out[i] = float((ld)rng.next() * (ld)kRandScale - 1.0L);

  // tuning
  ld fc = (ld)pitchMul * (ld)freq_ * (ld)0.5f / (ld)sr * (ld)kPi;
  fc = fc + fc;
  const float lim = float((ld)kPi * (ld)0.98f);
  if (!(fc <= (ld)lim)) fc = lim;
  float fNew;
  { ld s = std::sin(fc * (ld)0.5f); s = s + s; fNew = float(s); if (s > (ld)1.2f) fNew = 1.2f; }
  // resonance -> damping
  ld r = res, a = resMod;
  if (a > 1.0L) r = r + (1.0L - r) * 1.0L;
  else if (a < -1.0L) r = r * (-1.0L + 1.0L);
  else if (a <= 0.0L) r = r * (a + 1.0L);
  else r = r + (1.0L - r) * a;
  r = 1.0L - r; r = r * r; r = 1.0L - r;
  if (r > 1.0L) r = 1.0L; else if (r < 0.0L) r = 0.0L;
  const float dNew = float(1.0L - r * (ld)0.995f);
  const float invn = float(1.0L / (ld)n);
  const float gNew = float(((ld)amp * (ld)0.05f) / ((ld)dNew * (ld)fNew));

  if (fresh_) {   // warm-up: run the filter on (sr+1)/2 samples of noise
    g_ = gNew; f_ = fNew; d_ = dNew; fresh_ = false;
    const int cnt = int(((ld)sr + 1.0L) * 0.5L);   // ftol((sr + 1.0) * 0.5)
    for (int k = 0; k < cnt; k++) {
      const ld x = (ld)rng.next() * (ld)kRandScale - 1.0L;
      ld t1 = (ld)b1_ * f_ + l1_; l1_ = float(t1);
      ld xd = x * d_; const float tmp = float(xd);
      ld nb1 = (((xd - t1) - (ld)d_ * b1_) * f_ + b1_); b1_ = float(nb1);
      ld t2 = (ld)b2_ * f_ + l2_; l2_ = float(t2);
      ld h = ((ld)d_ * l1_ - t2) - (ld)d_ * b2_; h2_ = float(h);
      b2_ = float(h * f_ + b2_);
      ld L1 = nb1 * f_ + l1_; l1_ = float(L1);
      b1_ = float((((ld)tmp - L1) - (ld)d_ * b1_) * f_ + b1_);
      t2 = (ld)b2_ * f_ + l2_; l2_ = float(t2);
      b2_ = float((((ld)d_ * l1_ - t2) - (ld)d_ * b2_) * f_ + b2_);
    }
  }

  const float df = float(((ld)fNew - f_) * invn);
  const float dd = float(((ld)dNew - d_) * invn);
  const float dg = float(((ld)gNew - g_) * invn);
  for (int i = 0; i < n; i++) {
    const ld fe = (ld)df + f_; f_ = float(fe);
    const ld de = (ld)dd + d_; d_ = float(de);
    const float gs = float((ld)dg + g_); g_ = gs;
    const ld in = out[i];
    // iteration A
    ld t1 = fe * b1_ + l1_; l1_ = float(t1);
    b1_ = float(((de * in - t1) - de * b1_) * fe + b1_);
    ld t2 = fe * b2_ + l2_; l2_ = float(t2);
    ld h = (de * l1_ - t2) - de * b2_; h2_ = float(h);
    b2_ = float(h * fe + b2_);
    // iteration B
    t1 = fe * b1_ + l1_; l1_ = float(t1);
    b1_ = float(((de * in - t1) - de * b1_) * fe + b1_);
    t2 = fe * b2_ + l2_; l2_ = float(t2);
    h = (de * l1_ - t2) - de * b2_;
    b2_ = float(fe * h + b2_);
    out[i] = float((h + h2_) * gs);
  }
  g_ = gNew;
}

}  // namespace oatmeal
