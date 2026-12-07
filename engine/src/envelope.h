// Oatmeal rebuild — per-sample envelope (amp envelope; FUN_100050c0 / FUN_100522a0 / FUN_10005f80 / FUN_10005e10).
//
// Shape:
//   attack   x rises linearly 0..1, output = (2-x)*x  (parabolic)
//   hold     output 1 for N samples
//   decay 1  x falls exponentially 1 -> breakpoint, output = cubic smoothstep of x between the two levels
//   decay 2  same, breakpoint -> sustain (or rising, if sustain > breakpoint)
//   sustain  constant (a sustain below 0.001 ends the voice)
//   release  x falls exponentially; output = (x - 0.001) * scale, reaching 0 when x = 0.001 (release time = -60 dB)
//   every output sample passes through a one-pole smoother  y += (target - y) * (1 - 10^(-2000/sr))
#pragma once
#include <cstdint>

namespace oatmeal {

struct EnvelopeSettings {            // as stored in a program (the 0x44-byte envelope block)
  float fadeMs = 4, attackMs = 5, holdMs = 0, decay1Ms = 40, decay2Ms = 1000, releaseMs = 50;
  float breakpoint = 1, sustain = 0.5f;
  // derived per-sample coefficients (FUN_100522a0)
  float fadeRate = 0, attackRate = 0, decay1Mult = 1, decay2Mult = 1, releaseMult = 0, release2Mult = 0;
  int holdSamples = 0;
 private:
  void compute(int sampleRate);
 public:
  void update(int sampleRate);   // memoised: the result depends only on the 8 fields above and the rate
  static EnvelopeSettings fromProgram(const unsigned char* programData, int blockOffset);  // e.g. 0x2018 = amp env
};

class Envelope {
 public:
  enum State { Off = 0, Fade = 1, Attack = 2, Hold = 3, Decay1 = 4, Decay2Down = 5, Decay2Up = 6, Sustain = 7,
               Release = 8, FastRelease = 9 };
  void setSampleRate(int sr);
  void noteOn(const EnvelopeSettings& s, bool retrigger);   // FUN_10005f80
  void noteOff(const EnvelopeSettings& s, bool force);      // FUN_10005e10
  // Fills out[0..n). Returns false if the envelope is (now) finished. speed: envelope speed factor (1 = normal).
  bool process(const EnvelopeSettings& s, float* out, int n, float speed = 1.f, bool slowRelease = false);
  // FUN_10005a00: block-rate variant (filter and mod envelopes). One step of n samples; returns the level
  // (linear x, no shaping or smoothing). pedal: release (state 8) multiplier ^ (1/128).
  float processBlock(const EnvelopeSettings& s, int n, float speed, bool pedal);
  bool active() const { return state_ != Off; }   // the voice is freed as soon as this turns false
  State state() const { return state_; }
  float position() const { return x_; }   // +0xc (voice manager: steal threshold, re-strike velocity bonus)
  void reset() { state_ = Off; x_ = 0; y_ = 0; level_ = 1; relScale_ = 1; holdLeft_ = 0; }   // FUN_10005df0
 private:
  State state_ = Off;
  float x_ = 0;          // +0x0c  internal position
  float y_ = 0;          // +0x10  smoothed output
  float level_ = 1;      // +0x14  level at release start
  float relScale_ = 1;   // +0x18
  int holdLeft_ = 0;     // +0x1c
  float smooth_ = 0.1f;  // 1 - 10^(-1/(sr*0.0005))
  float shaped(const EnvelopeSettings& s) const;   // current output level before smoothing
};

}  // namespace oatmeal
