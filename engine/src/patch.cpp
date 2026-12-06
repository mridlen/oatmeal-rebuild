#include "patch.h"
#include <algorithm>
#include <cmath>

namespace oatmeal {

bool Patch::load(const unsigned char* p, size_t n) {
  if (n < 0x2848) return false;
  std::fill(d_.begin(), d_.end(), 0);
  std::memcpy(d_.data(), p, std::min<size_t>(n, kDataSize));
  rebuildUserTables();
  stale_ = true;
  return true;
}

float Patch::curve(int off, int v) const {
  using ld = long double;
  const ld x = (ld)(float)(v & 0x7f) * (ld)0.00787401572f * 64.0L;
  const int i0 = int(x);                                  // ftol truncates
  const ld fr = x - (ld)i0;
  const int a = i0 >= 63 ? 63 : i0, b = i0 + 1 >= 63 ? 63 : i0 + 1;
  return float((1.0L - fr) * (ld)f(off + 4 * a) + fr * (ld)f(off + 4 * b));
}

// recomputed at the start of every host block (Render, 100682f1..100683e8), the start ratio with base 2 rather than the
// octave ratio (as the original); the setParameter handler of 165 writes an octave-ratio start ratio to 0x2310, which
// note-ons read until the next block (Synth::setParameter)
Patch::PitchEnv Patch::pitchEnv(int sr) const {
  using ld = long double;
  PitchEnv e;
  const ld O = octaveRatio();
  const float start = f(0x230c), attack = f(0x2314), peak = f(0x231c), decay = f(0x2324), sus = f(0x232c),
              rel = f(0x2334);
  const float fsr = float(sr);
  e.on = i(0x2308) != 0;
  e.startR = start > -48.f ? float(std::pow(2.0L, (ld)start * (ld)(1.0f / 12.0f))) : 0.f;
  e.peakR = float(std::pow(O, (ld)peak * (ld)(1.0f / 12.0f)));
  e.susR = float(std::pow(O, (ld)sus * (ld)(1.0f / 12.0f)));
  e.attackRate = float(((ld)e.peakR - e.startR) / ((ld)fsr * attack * (ld)0.001f));
  e.decayCoef = float(std::pow((ld)e.susR / e.peakR, 1.0L / ((ld)fsr * decay * (ld)0.001f)));
  e.relCoef = float(std::pow(O, (ld)rel / (ld)(sr * 12)));
  e.velSens = f(0x251c);
  e.keyTrack = f(0x2248);
  e.keyRef = f(0x2364);
  return e;
}

void Patch::rebuildUserTables() {
  for (int k = 0; k < 2; k++) {
    float w[512];
    std::memcpy(w, &d_[0x10 + 0x800 * k], sizeof w);
    auto m = std::make_shared<MipSet>();
    m->buildUser(w);
    user_[k] = m;
  }
}

}  // namespace oatmeal
