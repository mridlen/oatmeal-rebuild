// Oatmeal rebuild — one oscillator. Render functions of the original:
//   FUN_10010650 normal, FUN_100111a0 hardsync (master/slave with BLEP correction), FUN_10012870 FM (modulator/carrier).
// 32-bit phase accumulator, linear interpolation between table samples, level ramped across the block.
// Pulse / User PWM = saw(phase) - saw(phase + pulsewidth).
// PWM: per block the PWM LFO phase advances, target width = pw + (sin(lfo) + 1) * depth (in cycles), and the width
//   ramps linearly to it across the block (shortest way round).
// Pitch: phase += base + extra; extra += step, where per block target = ftol((m-1)*base + .5),
//   step = ftol(int((target-extra)/n) + .5).
// Glide (FUN_10013ad0 + render loop): base slides to target by a per-sample integer step; the remaining-sample
//   count is checked at block start (<= n => jump to target), and the slide is clamped at the target.
// Hardsync: the master writes per sample the sub-sample position (1..32) of a phase wrap (0 = none); the slave
//   resets its phase to (pos-1)*((base+extra)>>5) and adds jump * kBlep[pos-1][0..15] into a 32-entry ring that is
//   mixed into the following samples.
// FM: the modulator (osc 1, silent) writes its output through a DC blocker and two one-pole lowpasses to modOut
//   (modOut[128] = block maximum); the carrier adds ftol((base+extra) * mod[i]) to its phase each sample and selects
//   its table for base+extra + ftol((base+extra)*mod[128]).
// Arithmetic follows the x87 code (extended intermediates, float stores).
// User / User PWM: as saw / pulse, reading the patch's user mip set (built by FUN_1000fc20).
#pragma once
#include <cstdint>
#include "wavetables.h"

namespace oatmeal {

enum class Wave { Sine = 0, Saw = 1, Pulse = 2, Triangle = 3, User = 4, UserPWM = 5 };

struct OscIO {
  float* out = nullptr;            // added into (may be null for the FM modulator)
  const int32_t* syncIn = nullptr; // hardsync slave
  int32_t* syncOut = nullptr;      // hardsync master
  const float* modIn = nullptr;    // FM carrier (needs [128] = block max)
  float* modOut = nullptr;         // FM modulator (writes [0..n-1] and [128])
  int sampleRate = 44100;          // FM modulator filter coefficients
};

class Oscillator {
 public:
  void setWave(Wave w) { wave_ = w; }
  void setUserTable(const MipSet* t) { user_ = t; }           // for Wave::User / UserPWM
  void setPhase(uint32_t p) { phase_ = p; }
  void setIncrement(uint32_t inc) { inc_ = inc; }               // FUN_10013ac0: base increment (+0x18)
  void glideTo(uint32_t target, uint32_t samples);             // FUN_10013ad0
  void stopGlide() { gliding_ = false; }
  uint32_t increment() const { return inc_; }
  uint32_t glideTarget() const { return target_; }
  uint32_t glideRemaining() const { return glideCount_; }
  bool gliding() const { return gliding_; }
  void setPitchMultiplier(float m) { mult_ = m; }              // per block; extra inc ramps to (m-1)*base
  void resetExtra() { extra_ = 0; }
  void reset() { level_ = 0; snap_ = true; extra_ = 0; }   // FUN_100104d0 (voice reset; phases are set separately)
  void setPulseWidth(uint32_t pw) { pwBase_ = pw; }           // 2^31 = 50 %
  void setPwm(uint32_t lfoInc, float depth) { pwmInc_ = lfoInc; pwmDepth_ = depth; }   // depth in cycles (x0.5 applied)
  void setPwmPhase(uint32_t p) { pwmPhase_ = p; }
  void setLevel(float target) { targetLevel_ = target; }      // reached by the end of the next block
  void resetLevel(float level) { level_ = targetLevel_ = level; }
  void snapLevel() { snap_ = true; }                           // +0xc: next render starts at the target level
  static uint32_t incrementFor(double hz, double sampleRate);
  void renderAdd(float* out, int n) { OscIO io; io.out = out; render(io, n); }   // normal mode
  void render(const OscIO& io, int n);
  // FUN_10010600: unison copies take these from the voice's first osc each block (phase, pitch-mod increment,
  // current level/width and PWM phase stay their own)
  void copySettingsFrom(const Oscillator& o) {
    wave_ = o.wave_; targetLevel_ = o.targetLevel_; inc_ = o.inc_; target_ = o.target_; glideCount_ = o.glideCount_;
    glideStep_ = o.glideStep_; gliding_ = o.gliding_; pwBase_ = o.pwBase_; pwmDepth_ = o.pwmDepth_; pwmInc_ = o.pwmInc_;
  }
 private:
  Wave wave_ = Wave::Sine;
  const MipSet* user_ = nullptr;
  uint32_t phase_ = 0, inc_ = 0, pw_ = 0x80000000u, pwBase_ = 0x80000000u;   // pw_ starts at 50 %, never reset at note-on
  uint32_t pwmPhase_ = 0, pwmInc_ = 0;
  float pwmDepth_ = 0;
  uint32_t target_ = 0, glideCount_ = 0;   // +0x1c, +0x20
  int32_t glideStep_ = 0;                  // +0x24
  bool gliding_ = false;                   // +0x28
  int32_t extra_ = 0;     // +0x14: pitch-modulation increment, ramped linearly within a block
  float mult_ = 1.f;
  float level_ = 0, targetLevel_ = 0;      // +0x8, +0x4
  bool snap_ = true;                       // +0xc (set by voice reset FUN_100104d0)
  float blep_[32] = {};                    // +0x44.. hardsync correction ring
  uint32_t blepIdx_ = 0;                   // +0xc4
  float fmLp1_ = 0, fmLp2_ = 0, fmX1_ = 0, fmY1_ = 0;   // +0xc8 +0xcc +0xd0 +0xd4 (FM modulator filters)
};

}  // namespace oatmeal
