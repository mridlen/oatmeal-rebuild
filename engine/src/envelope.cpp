#include "x87.h"
#include "envelope.h"
#include <cmath>
#include <cstring>

namespace oatmeal {

namespace {
// cubic smoothstep between levels a and b, evaluated at x (a < or > b); slope 0 at both ends
// the per-sample decay target as evaluated in 100050c0 (80-bit, u = 1 or sustain, v = breakpoint)
inline long double smoothLd(float u, float v, float x) {
  using ld = long double;
  const ld t0 = (ld)u - (ld)v, t1 = (ld)u * (ld)v * (ld)-6.0f, t2 = (ld)u + (ld)v;
  ld d = t0 * t0; if (d < (ld)1e-8f) d = (ld)1e-8f;
  const ld D = 1.0L / d, S = t2 * D;
  return (((D * (ld)-2.0f * (ld)x + S * (ld)3.0f) * (ld)x + t1 * D) * (ld)x) + S * (ld)u * (ld)v;
}
// y = (t - y) * a + y with an 80-bit t, rounded once
inline float stepLd(long double t, float y, float a) { return float((t - (long double)y) * (long double)a + (long double)y); }
inline float smoothstep(float a, float b, float x) {
  float d = (a - b) * (a - b);
  if (d < 1e-8f) d = 1e-8f;
  d = 1.f / d;
  float s = (a + b) * d;
  return s * a * b + (a * b * -6.f * d + (s * 3.f + d * -2.f * x) * x) * x;
}
}  // namespace

// FUN_100522a0: every coefficient is evaluated on the x87 (extended intermediates, sr as an integer operand) and
// rounded once when stored; the sample counts are stored as floats before their 1/n exponents; pow = 80-bit _CIpow.
namespace {
struct EnvMemo { float in[8]; int sr = 0; bool used = false; EnvelopeSettings out; };
}

// The original recomputes these for every envelope of every voice on every block; with 80-bit pow (glibc powl, far
// slower than the original's fyl2x/f2xm1) that was about half the CPU time. Inputs almost never change: a small
// per-thread cache gives the identical result.
void EnvelopeSettings::update(int sr) {
  const float in[8] = {fadeMs, attackMs, holdMs, decay1Ms, decay2Ms, releaseMs, breakpoint, sustain};
  uint32_t h = uint32_t(sr);
  for (float f : in) { uint32_t u; std::memcpy(&u, &f, 4); h = (h ^ u) * 0x9e3779b1u; }
  thread_local EnvMemo memo[64];
  EnvMemo& m = memo[h >> 26];
  if (m.used && m.sr == sr && std::memcmp(m.in, in, sizeof in) == 0) { *this = m.out; return; }
  compute(sr);
  std::memcpy(m.in, in, sizeof in); m.sr = sr; m.out = *this; m.used = true;
}

void EnvelopeSettings::compute(int sr) {
  using ld = long double;
  const ld isr = (ld)sr;
  fadeRate = float((ld)1000.f / (isr * (ld)fadeMs));
  attackRate = float((ld)1000.f / (isr * (ld)attackMs));
  holdSamples = int((ld)holdMs * isr * (ld)0.001 + (ld)0.5);   // ftol
  auto count = [&](float ms, float k) { float n = float(isr * (ld)ms * (ld)k); return n < 1.f ? 1.f : n; };
  if (breakpoint > 0.998f) breakpoint = 1.f;
  {
    const float b = breakpoint < 1e-6f ? 1e-6f : breakpoint;
    decay1Mult = float(powc((ld)b, 1.0L / (ld)count(decay1Ms, 0.001f)));
  }
  if (sustain > 0.998f) sustain = 1.f;
  {
    const float bp = breakpoint < 1e-6f ? 1e-6f : breakpoint;
    float r = float((ld)sustain / (ld)bp); if (r < 1e-6f) r = 1e-6f;
    decay2Mult = float(powc((ld)r, 1.0L / (ld)count(decay2Ms, 0.001f)));
  }
  releaseMult = float(powc(10.0L, (ld)-3.f / (ld)count(releaseMs, 0.001f)));
  release2Mult = float(powc(10.0L, (ld)-3.f / (ld)count(releaseMs, 0.0005f)));
}

EnvelopeSettings EnvelopeSettings::fromProgram(const unsigned char* d, int off) {
  auto f = [&](int o) { float v; std::memcpy(&v, d + off + o, 4); return v; };
  EnvelopeSettings s;
  s.fadeMs = f(0x00); s.attackMs = f(0x04); s.holdMs = f(0x08); s.decay1Ms = f(0x0c);
  s.decay2Ms = f(0x10); s.releaseMs = f(0x14); s.breakpoint = f(0x2c); s.sustain = f(0x34);
  return s;
}

void Envelope::setSampleRate(int sr) {
  smooth_ = float(1.0L - powc(10.0L, (long double)-1.f / ((long double)sr * (long double)0.0005f)));   // x87
}

float Envelope::shaped(const EnvelopeSettings& s) const {
  switch (state_) {
    case Fade: case Attack: return float((2.0L - (long double)x_) * (long double)x_);
    case Decay1: return float(smoothLd(1.f, s.breakpoint, x_));
    case Decay2Down: case Decay2Up: return float(smoothLd(s.sustain, s.breakpoint, x_));
    default: return x_;
  }
}

void Envelope::noteOn(const EnvelopeSettings& s, bool retrigger) {
  const State st = state_;
  if (st == Off) { y_ = 0; x_ = 0; }
  else if (st == Decay1 || st == Decay2Down || st == Decay2Up) x_ = shaped(s);
  if (st != Attack && st != Fade && st != Off) {   // map level back onto the attack parabola
    if (x_ < 1e-6f) x_ = 0;                        // (constants 0x1007be84 / 0x1007be80, approx.)
    else if (x_ <= 0.999999f) x_ = 1.f - std::sqrt(1.f - x_);
    else x_ = 1.f;
  }
  holdLeft_ = 0;
  state_ = (retrigger && st != Off) ? Fade : Attack;
}

void Envelope::noteOff(const EnvelopeSettings& s, bool force) {
  if (!(force && state_ != Off)) {
    if (state_ == Off || state_ > Sustain) return;
    level_ = shaped(s);
    x_ = level_;
    if (level_ < 0.001f) { state_ = Off; return; }
    relScale_ = level_ / (level_ - 0.001f);
  }
  state_ = Release;
}

bool Envelope::process(const EnvelopeSettings& s, float* out, int n, float speed, bool slowRelease) {
  if (speed < 0.01f) speed = 0.01f;
  if (state_ == Off) { for (int k = 0; k < n; k++) out[k] = 0.f; return false; }
  const float a = smooth_;
  const float bp = s.breakpoint < 1e-4f ? 1e-4f : s.breakpoint;
  const float sus = s.sustain < 1e-4f ? 1e-4f : s.sustain;
  using ld = long double;   // _CIpow: 80-bit pow, rounded on store
  const float d1 = float(powc((ld)s.decay1Mult, (ld)speed));
  const float d2 = float(powc((ld)s.decay2Mult, (ld)speed));
  const float relSpeed = slowRelease ? float((ld)speed * (ld)0.0078125f) : speed;
  const float rel = float(powc((ld)s.releaseMult, (ld)relSpeed));
  const float rel2 = float(powc((ld)s.release2Mult, (ld)speed));
  // block-start direction fix-ups for decay 2
  if (state_ == Decay2Down) { if (sus > bp) state_ = Decay2Up; else if (bp == sus) state_ = Sustain; }
  else if (state_ == Decay2Up) { if (bp > sus) state_ = Decay2Down; else if (bp == sus) state_ = Sustain; }
  if (state_ == Decay2Down) { if (bp < x_) x_ = bp; else if (x_ < sus) x_ = sus; }
  else if (state_ == Decay2Up) { if (x_ < bp) x_ = bp; else if (sus < x_) x_ = sus; }

  auto afterPeak = [&]() {   // where to go once the level reaches 1
    if (1.f <= bp) state_ = (1.f <= sus) ? Sustain : Decay2Down;
    else state_ = Decay1;
  };
  int i = 0;
  while (i < n) {
    switch (state_) {
      case Fade:
        for (; i < n; i++) {
          y_ = stepLd((2.0L - (long double)x_) * (long double)x_, y_, a); out[i] = y_;
          x_ -= speed * s.fadeRate;
          if (x_ <= 0.f) { x_ = 0; state_ = Attack; break; }
        }
        break;
      case Attack:
        for (; i < n; i++) {
          y_ = stepLd((2.0L - (long double)x_) * (long double)x_, y_, a); out[i] = y_;
          x_ += speed * s.attackRate;
          if (x_ >= 1.f) {
            x_ = 1.f;   // next stage recomputes this same sample (as the original)
            if (s.holdSamples != 0) {   // 10005383: hold = ftol(holdSamples * speed)
              state_ = Hold; holdLeft_ = int((int64_t)((ld)(unsigned)s.holdSamples * (ld)speed));
            }
            else afterPeak();
            break;
          }
        }
        break;
      case Hold:
        for (; i < n; i++) {
          y_ = stepLd(x_, y_, a); out[i] = y_;
          if (--holdLeft_ < 0) { afterPeak(); break; }
        }
        break;
      case Decay1:
        for (; i < n; i++) {
          y_ = stepLd(smoothLd(1.f, bp, x_), y_, a); out[i] = y_;
          x_ *= d1;
          if (x_ <= bp) { x_ = bp; state_ = (sus > bp) ? Decay2Up : (bp > sus ? Decay2Down : Sustain); break; }
        }
        break;
      case Decay2Down:
        for (; i < n; i++) {
          y_ = stepLd(smoothLd(sus, bp, x_), y_, a); out[i] = y_;
          x_ *= d2;
          if (x_ <= sus) { x_ = sus; state_ = Sustain; break; }
        }
        break;
      case Decay2Up:
        for (; i < n; i++) {
          y_ = stepLd(smoothLd(sus, bp, x_), y_, a); out[i] = y_;
          x_ *= d2;
          if (x_ >= sus) { x_ = sus; state_ = Sustain; break; }
        }
        break;
      case Sustain:
        for (; i < n; i++) {
          y_ = stepLd(x_, y_, a); out[i] = y_;
          x_ = s.sustain;
          if (y_ < 0.001f) { x_ = 0; state_ = Off; i++; break; }
        }
        break;
      case Release:
      case FastRelease: {
        const float m = state_ == Release ? rel : rel2;
        for (; i < n; i++) {
          if (x_ <= 0.001f) { x_ = 0; y_ = float(-(long double)y_ * (long double)a + (long double)y_); }
          else { y_ = stepLd(((long double)x_ - (long double)0.001f) * (long double)relScale_, y_, a); x_ *= m; }
          out[i] = y_;
          if (y_ < 1e-6f) { x_ = 0; state_ = Off; i++; break; }
        }
        break;
      }
      case Off:
        for (; i < n; i++) out[i] = 0.f;
        return true;
    }
  }
  return true;
}

float Envelope::processBlock(const EnvelopeSettings& s, int n, float speed, bool pedal) {
  using ld = long double;
  if (speed < 0.01f) speed = 0.01f;
  if (state_ == Off) return 0.f;
  float bp = s.breakpoint;
  if (bp < 9.99999997e-07f) bp = 9.99999997e-07f;
  const float sus = s.sustain;
  const float rel = pedal ? float(powc((ld)s.releaseMult, (ld)0.0078125)) : s.releaseMult;
  const ld ns = (ld)n * (ld)speed;
  int st = state_;
  // direction fix-ups for decay 2
  if (st == Decay2Down) { if (bp < sus) st = Decay2Up; else if (bp == sus) st = Sustain; }
  else if (st == Decay2Up) { if (!(bp <= sus)) st = Decay2Down; else if (bp == sus) st = Sustain; }
  if (st == Decay2Down) { if (x_ > bp) x_ = bp; else if (x_ < sus) x_ = sus; }
  else if (st == Decay2Up) { if (x_ < bp) x_ = bp; else if (x_ > sus) x_ = sus; }
  if (st == Fade) {
    const ld v = (ld)x_ - (ld)n * (ld)s.fadeRate * (ld)speed;
    x_ = float(v);
    if (v <= 0) { x_ = 0; st = Attack; }
  }
  if (st == Attack) {
    const ld v = (ld)n * (ld)s.attackRate * (ld)speed + (ld)x_;
    x_ = float(v);
    if (v >= 1) {
      x_ = 1.f;
      if (s.holdSamples > 0) { st = Hold; holdLeft_ = s.holdSamples; }
      else st = bp < 1.f ? Decay1 : sus < 1.f ? Decay2Down : Sustain;
    }
  }
  if (st == Hold) {
    int k = int(ns);   // ftol
    if (k < 1) k = 1;
    holdLeft_ -= k;
    if (holdLeft_ < 0) st = bp < 1.f ? Decay1 : sus < 1.f ? Decay2Down : Sustain;
  }
  if (st == Decay1) {
    const ld v = powc((ld)s.decay1Mult, ns) * (ld)x_;
    x_ = float(v);
    if (v <= bp) st = bp < sus ? Decay2Up : bp > sus ? Decay2Down : Sustain;
  }
  if (st == Decay2Down) {
    const ld v = powc((ld)s.decay2Mult, ns) * (ld)x_;
    x_ = float(v);
    if (v <= sus) { st = Sustain; x_ = sus; }
  }
  if (st == Decay2Up) {
    const ld v = powc((ld)s.decay2Mult, ns) * (ld)x_;
    x_ = float(v);
    if (v >= sus) { st = Sustain; x_ = sus; }
  }
  if (st == Sustain) {
    x_ = sus;
    if (!(sus >= 0.00100000005f)) { x_ = 0; st = Off; }
  }
  if (st == Release || st == FastRelease) {
    const ld v = powc((ld)(st == Release ? rel : s.release2Mult), ns) * (ld)x_;
    x_ = float(v);
    if (v < (ld)0.00100000005f) { x_ = 0; st = Off; }
  }
  state_ = State(st);
  return x_;
}

}  // namespace oatmeal
