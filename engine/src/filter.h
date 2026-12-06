// Oatmeal rebuild — voice filter (FUN_10007450; object +0 settings = patch+0x2058, +4 context, +8 "filter 2",
// +0xc filter envelope, +0x30 fresh flag, per-type state from +0x34). Reset FUN_10007310.
// Per chunk: the filter envelope steps once (block envelope), cutoff/resonance/coefficients are computed, and
// coefficients ramp linearly over the chunk from the previous chunk's values towards a target that is itself
// smoothed: target = (new - old) * s + old, s = 1 - 10^(-1.5 n / (0.02 sr)) (snapped on the first chunk).
#pragma once
#include "envelope.h"

namespace oatmeal {

class Patch;

struct FilterInputs {
  float velocity = 1.f;     // voice +0x2a08 (velocity curve value)
  float aftertouch = 0.f;   // the voice's aftertouch value
  float keyFreq = 440.f;    // keytrack: frequency and multiplier, log2(keyFreq / tune * keyMul)
  float keyMul = 1.f;
  float envSpeed = 1.f;     // envelope speed (mod-matrix speed * envelope key tracking)
  float cutoffMod = 0.f;    // p4: semitones (mod matrix), 0 = none
  float resMod = 0.f;       // p5: resonance modulation (mod matrix)
  float lfo1 = 0.f, lfo2 = 0.f;   // p4/p5 LFO values (already scaled by the LFO depth factors)
  float x = 0.f, y = 0.f;         // XY pad (after the XY-depth factor and clamp)
  const float* cc = nullptr;      // CC 1..6 values (0..1); nullptr = all 0
  bool pedal = false;
};

class Filter {
 public:
  explicit Filter(bool second = false) : second_(second) { reset(); }
  void reset();                                        // FUN_10007310
  int type(const Patch& p) const;                      // 0 = off
  // filters buf[0..n) in place (no-op when the type is off; the filter envelope then does not advance)
  void process(const Patch& p, int sampleRate, float* buf, int n, const FilterInputs& in);
  // envelope settings: filter 1 uses the block at patch+0x205c (F attack..release params); filter 2 the block at
  // +0x209c, which the plugin rebuilds before every host block (10068228): hold, attack, decays and release =
  // filter 1's times "F envspeed" (0x20f4), breakpoint and sustain copied, fade its own (4 ms default).
  EnvelopeSettings envSettings(const Patch& p) const;
  Envelope& env() { return env_; }
 private:
  bool second_;
  Envelope env_;
  bool fresh_ = true;
  float st_[0x88] = {};   // object words from +0x34 (index = (offset - 0x34) / 4)
  float& w(int off) { return st_[(off - 0x34) / 4]; }
};

}  // namespace oatmeal
