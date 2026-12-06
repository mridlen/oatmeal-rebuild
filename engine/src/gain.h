// Oatmeal rebuild — per-note velocity gain and output gain.
#pragma once
#include <algorithm>
#include <cmath>

namespace oatmeal {

// Velocity value passed to note-on: the patch velocity curve (Patch::velocityCurve, 0x256c), plus the amp env
// position on a re-strike (VoiceManager).

// Per block (10061e2c): sens = "Velocity sensitivity" raw -1..+1. sens > 0: r^(2*sens); else 1 + sens*r.
// The voice multiplies this by its random-amp factor and applies it (smoothed) at the voice output.
inline float velocityGain(float r, float sens) {
  if (sens > 0.f) return float(std::pow((long double)r, (long double)sens + (long double)sens));
  return float((long double)sens * r + 1.0L);
}

// "Output gain" is stored as a linear factor (display = 20*log10). Init patch: 0.1 (-20 dB).
inline float dbToLinear(float db) { return std::pow(10.f, db / 20.f); }

}  // namespace oatmeal
