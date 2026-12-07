#include "x87.h"
#include "oscillator.h"
#include <cmath>
#include "blep_tables.h"

namespace oatmeal {

using ld = long double;

uint32_t Oscillator::incrementFor(double hz, double sr) {
  return uint32_t(std::llround(hz / sr * 4294967296.0));
}

// fild (ph & mask); fmul scale; (1-frac)*T[i] + frac*T[i+1]   (all on the x87 stack)
static inline ld readLerp(const TableView& t, uint32_t ph) {
  const uint32_t i = ph >> t.shift;
  const ld fr = (ld)(ph & t.fracMask) * (ld)t.fracScale;
  return (1.0L - fr) * (ld)t.table[i] + fr * (ld)t.table[i + 1];
}

void Oscillator::glideTo(uint32_t target, uint32_t samples) {
  const ld cur = inc_, tgt = target;
  target_ = target;
  if (std::fabs((double)(cur - tgt)) > 1000.0) {
    const ld diff = tgt - cur;
    ld q = diff / (ld)samples;
    q = q > 0 ? q + 0.5L : q - 0.5L;
    glideStep_ = int32_t((int64_t)q);
    gliding_ = true;
    glideCount_ = uint32_t((int64_t)(std::fabs((double)(diff / (ld)glideStep_)) + 0.5));
  } else {
    inc_ = target; glideStep_ = 0; glideCount_ = 0; gliding_ = false;
  }
}

void Oscillator::render(const OscIO& io, int n) {
  if (n <= 0) return;
  if (glideStep_ == 0) {
    glideCount_ = 0;
    if (gliding_) inc_ = target_;
    gliding_ = false;
  }
  const Wavetables& wt = Wavetables::get();
  // pitch-modulation ramp
  const ld tgt = (ld)(mult_ - 1.0f) * (ld)(int32_t)inc_ + 0.5L;
  const int32_t target = int32_t(int64_t(tgt));             // _ftol: 64-bit truncation, low 32 bits (wraps)
  const int32_t q = int32_t(uint32_t(target) - uint32_t(extra_)) / n;   // 32-bit difference (wraps), as the original
  const int32_t pstep = int32_t(int64_t((ld)q + 0.5L));
  if (snap_) { level_ = targetLevel_; snap_ = false; }
  const float step = float(((ld)targetLevel_ - level_) / (ld)n);

  // FM modulator filter coefficients (only when writing modOut)
  float fmA = 1.f, fmB = 0.5f;
  if (io.modOut) {
    const float sr = float(io.sampleRate);
    fmA = float(1.0L - powc(10.0L, (ld)-3.0f / ((ld)sr * (ld)0.002f)));
    fmB = float(powc(10.0L, (ld)-2.0f / ((ld)sr * (ld)0.01f)));
  }
  const float fmC = float((ld)fmB + fmB - 1.0L);

  uint32_t selInc = inc_ + uint32_t(extra_);
  if (io.modIn) selInc += uint32_t((int64_t)((ld)selInc * (ld)io.modIn[128]));
  TableView tv;
  if (wave_ == Wave::Sine) tv = TableView{wt.sine(), 17, 0x1ffff, 1.f / 131072.f};
  else if ((wave_ == Wave::User || wave_ == Wave::UserPWM) && user_) tv = Wavetables::select(*user_, selInc);
  else tv = Wavetables::select(wave_ == Wave::Triangle ? wt.triangle() : wt.saw(), selInc);

  bool up = false;
  if (gliding_) {
    if (glideCount_ <= uint32_t(n)) { glideCount_ = 0; glideStep_ = 0; inc_ = target_; gliding_ = false; }
    else glideCount_ -= uint32_t(n);
    up = target_ > inc_;
  }
  const bool glide = gliding_;
  const bool pulse = wave_ == Wave::Pulse || wave_ == Wave::UserPWM;
  uint32_t pwStep = 0;
  if (pulse) {
    if (std::fabs(pwmDepth_) <= 1e-4f) pw_ = pwBase_;
    else {
      pwmPhase_ += pwmInc_ * uint32_t(n);
      const float lfo = wt.sine()[pwmPhase_ >> 17];
      ld target = ((ld)pwBase_ * (ld)(1.f / 4294967296.f) + ((ld)lfo + 1.0L) * (ld)pwmDepth_) * 4294967296.0L;
      ld diff = target - (ld)pw_;
      if (diff > 2147483648.0L) diff -= 4294967296.0L;
      else if (diff < -2147483648.0L) diff += 4294967296.0L;
      diff /= n;
      if (diff < 0) diff += 4294967296.0L;
      pwStep = uint32_t((uint64_t)std::floor((double)(diff + 0.5L)));
    }
  }
  const bool normal = !io.syncIn && !io.syncOut && !io.modIn && !io.modOut;
  const bool sync = io.syncIn || io.syncOut;
  ld runMax = 0.0L;              // FM modulator block maximum
  uint32_t prevPhase = phase_;   // hardsync master wrap detection
  for (int s = 0; s < n; s++) {
    const ld lvl = (ld)step + level_; level_ = float(lvl);
    if (pulse) pw_ += pwStep;
    if (glide && gliding_) {
      inc_ += uint32_t(glideStep_);
      if (up ? inc_ > target_ : inc_ < target_) { inc_ = target_; glideStep_ = 0; glideCount_ = 0; gliding_ = false; }
    }
    if (io.modIn) phase_ += uint32_t((int64_t)((ld)(uint32_t)(inc_ + uint32_t(extra_)) * (ld)io.modIn[s]));
    const ld s1 = readLerp(tv, phase_);
    const ld s2 = pulse ? readLerp(tv, phase_ + pw_) : 0.0L;
    if (normal) {   // FUN_10010650: out += s1*lvl; out -= s2*float(lvl)  (two separate stores)
      io.out[s] = float((ld)io.out[s] + s1 * lvl);
      if (pulse) io.out[s] = float((ld)io.out[s] - s2 * (ld)level_);
    } else if (sync) {   // FUN_100111a0
      const ld v = s1 - s2;
      if (io.out) io.out[s] = float((v + (ld)blep_[blepIdx_]) * lvl + (ld)io.out[s]);
      blep_[blepIdx_] = 0.f;
      blepIdx_ = (blepIdx_ + 1) & 31;
      phase_ += uint32_t(extra_) + inc_;
      if (io.syncIn && io.syncIn[s] != 0) {
        const int pos = io.syncIn[s];
        const uint32_t np = uint32_t(pos - 1) * ((uint32_t(extra_) + inc_) >> 5);
        phase_ = np;
        const ld a = readLerp(tv, np), b = pulse ? readLerp(tv, np + pw_) : 0.0L;
        const ld jump = (a - v) - b;
        const float* tab = kBlep[(pos - 1) & 31];
        for (int j = 0; j < 16; j++) {
          float& r = blep_[(blepIdx_ + j) & 31];
          r = float(jump * (ld)tab[j] + (ld)r);
        }
      }
      if (io.syncOut) {
        int32_t pos = 0;
        if (phase_ < prevPhase) {
          const uint32_t d = (uint32_t(extra_) + inc_) >> 5;
          uint32_t p = phase_;
          pos = 1;
          do { p -= d; if (phase_ <= p) break; pos++; } while (pos < 32);
        }
        io.syncOut[s] = pos;
      }
      extra_ += pstep;
      prevPhase = phase_;
      continue;
    } else {   // FUN_10012870 (FM)
      const ld v = (s1 - s2) * lvl;
      if (io.out) io.out[s] = float(v + (ld)io.out[s]);
      if (io.modOut) {
        fmY1_ = float((v - (ld)fmX1_) * (ld)fmB + (ld)fmC * (ld)fmY1_);
        fmX1_ = float(v);
        const ld l1 = ((ld)fmY1_ - fmLp1_) * (ld)fmA + (ld)fmLp1_; fmLp1_ = float(l1);
        const float l2 = float((l1 - (ld)fmLp2_) * (ld)fmA + (ld)fmLp2_); fmLp2_ = l2;
        if ((ld)l2 > runMax) runMax = l2;
        io.modOut[s] = l2;
      }
    }
    phase_ += uint32_t(extra_) + inc_;
    extra_ += pstep;
  }
  if (io.modOut) io.modOut[128] = float(runMax);
}

}  // namespace oatmeal
