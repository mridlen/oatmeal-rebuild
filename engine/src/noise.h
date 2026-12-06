// Oatmeal rebuild — noise generator (voice +0x20; FUN_1000f310 render, FUN_1000f2a0/f2b0 freq + glide,
// FUN_1000f280 reset). White noise rand()*2^-14 - 1; with resonance > 0 it is band-passed by two cascaded,
// 2x-iterated state-variable filters tuned to the note frequency. Arithmetic mirrors the x87 code (extended
// intermediates, float stores) for bit-exact output.
#pragma once
#include <cstdint>
#include "rand.h"

namespace oatmeal {

class Patch;

class Noise {
 public:
  void reset() { fresh_ = true; l1_ = l2_ = b1_ = b2_ = h2_ = 0; g_ = 0; }   // FUN_1000f280 (voice reset)
  void setFrequency(float hz) { freq_ = hz; }                               // FUN_1000f2a0
  void glideTo(float hz, uint32_t samples);                                 // FUN_1000f2b0
  // Writes n samples into out (overwrites). pitchMul = voice pitch multiplier M, aftertouch 0..1,
  // ampFactor = velocity gain, resMod = resonance modulation (0 = none).
  void render(const Patch& p, Rand& rng, int sampleRate, float* out, int n,
              float pitchMul, float aftertouch, float ampFactor, float resMod);
 private:
  float freq_ = 0, target_ = 0, step_ = 0;   // +0xc, +0x10, +0x1c
  int32_t glideCount_ = 0;                  // +0x18
  bool gliding_ = false;                    // +0x14
  bool fresh_ = true;                       // +0x8
  float l1_ = 0, l2_ = 0, b1_ = 0, b2_ = 0, h2_ = 0;   // +0x20 +0x24 +0x28 +0x2c +0x30
  float f_ = 0, d_ = 1, g_ = 0;                        // +0x34 +0x38 +0x3c
};

}  // namespace oatmeal
