// Oatmeal rebuild — LFO (object 0x18 bytes: +0 program, +4 context, +8 which (0 = LFO 1, 1 = LFO 2), +0xc phase,
// +0x10 / +0x14 random values r0 / r1). Ctor FUN_10009340, reset FUN_100093a0, tick FUN_10009470,
// waveform tables FUN_10009250.
//
// tick(n, X, Y): advances the phase by inc * n' and returns the value in [0, 1] (80-bit):
//   n' = n, or ftol(2^(2s) * n + .5) when |s| > 0.01, s = sum of the XY pad terms with target "LFO speed"
//        (X * Xdepth, Y * Ydepth; LFO 2 also adds the LFO 1 speed terms, first — a quirk of the original)
//   speed (0x215c / 0x2180), quantize (0x2520 / 0x2524): s*3 < 2 ? 1/floor(1/s + .5) : floor(s + .5)
//   period (samples) by unit (0x2150 / 0x2174): ms, cs, s (* sample rate), 3..17 tempo sync (* samples per
//   quarter note * K); inc = ftol(2^32 / period + .5)
//   shape (0x2154 / 0x2178): 0 sine, 1 saw, 2 square, 3 triangle (32769-entry tables, 15-bit index + 17-bit
//   fraction), 4 smooth random, 5 stepping random (a new random value each time the phase wraps), 6 user
//   (the program's 512-entry table, 0x1018 / 0x1818)
#pragma once
#include <cstdint>
#include "patch.h"
#include "rand.h"

namespace oatmeal {

struct LfoContext { int sampleRate = 44100; double samplesPerQuarter = 0.0; };

class Lfo {
 public:
  void init(bool second, Rand* r);                       // FUN_10009340 (2 rand calls)
  void reset(const Patch* p, Rand* r);                   // FUN_100093a0 (3 rand calls with a program, else 2)
  long double tick(const Patch& p, const LfoContext& c, int n, float x, float y, Rand* r);
 private:
  bool second_ = false;
  uint32_t phase_ = 0;
  float r0_ = 0.f, r1_ = 0.f;
};

}  // namespace oatmeal
