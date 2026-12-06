#include "voice.h"
#include <cstring>
#include <cmath>
#include <utility>
#include "gain.h"

namespace oatmeal {

// 1000dedf: tune * O^((note-69 + offset) * (1/12 as double)), offset = random freq (float semitones)
double noteFrequency(const Patch& p, int note, float offset) {
  using ld = long double;
  return double(std::pow((ld)p.octaveRatio(), ((ld)((note & 0xff) - 69) + (ld)offset) * (ld)(1.0 / 12.0)) * (ld)p.tuneMain());
}

float pitchOffset(const Patch& p, int note, float bend) {   // 1000d981: cents*0.01f + G*12f + bend, stored float
  long double c = (long double)p.noteTuneCents((note & 0xff) % 12) * (long double)0.01f +
                  (long double)p.globalTranspose() * 12.0L + bend;
  return float(c);
}

// O^(C/12) as the voice computes it per block (10060f10): extended precision, stored to float
static float pitchMultiplier(const Patch& p, float c) {
  long double e = (long double)c * (long double)(1.0f / 12.0f);
  return float(std::pow((long double)p.octaveRatio(), e));
}

static uint32_t hzToInc(long double hz, int sr) {
  return uint32_t((uint64_t)std::floor((double)(hz * 4294967296.0L / sr + 0.5L)));
}

Voice::Voice() {
  for (int k = 0; k < kUnison; k++) fac_[k] = uniGL_[k] = uniGR_[k] = 1.f;   // voice reset (1005d43b)
}

// 10060d0e: per-block pitch factors of the unison copies (+0x1be0)
void Voice::unisonFactors(const Patch& p, int N, float D) {   // D: detune (cents) after the mod matrix
  using ld = long double;
  const ld O = p.octaveRatio();
  const float R = p.unisonDetuneRand();
  auto powO = [&](ld e) { return float(std::pow(O, e)); };
  if (N < 2) { fac_[0] = 1.f; return; }
  int k0 = 0, pairs;
  if (N & 1) {
    fac_[0] = R > 0.f ? powO((ld)R * rnd1_[0] * D * (ld)0.000833333354f) : 1.f;
    k0 = 1; pairs = ((N - 2) >> 1) + 1;
  } else {
    pairs = ((N - 1) >> 1) + 1;
  }
  const float step = float(1.0L / ((ld)pairs * 1200.0L));
  const float oneMinusR = float(1.0L - R);
  for (int k = k0; k < N; k++) {
    const float sD = (k & 1) ? -D : D;
    const int idx = ((N & 1) ? ((k - 1) >> 1) : (k >> 1)) + 1;
    fac_[k] = powO(((ld)idx * step * oneMinusR + (ld)R * rnd1_[k]) * sD);
  }
}

// 10061455; p2 = matrix pitch of osc 2 (semitones): exponent float(p2 / 12) + transpose
uint32_t Voice::osc2Increment(const Patch& p, uint32_t base1, float p2) const {
  long double f1 = (long double)base1 * (long double)sr_ * (1.0L / 4294967296.0L);
  const long double e = (long double)float((long double)p2 * (long double)(1.0f / 12.0f)) + (long double)p.osc2Transpose();
  long double f2 = f1 * std::pow((long double)p.octaveRatio(), e) + p.osc2DetuneHz();
  return hzToInc(f2, sr_);
}

// FUN_1005d100 + reset(null) + FUN_1005d260 -> reset(program). rand(): the 32 osc constructors (FUN_10010330, two
// each: phase and PWM phase << 17) and two FUN_10009340 (two each).
void Voice::create(const Patch& p) {
  if (mainRand_) mainRand_->skip(64);
  lfo_[0].init(false, mainRand_); lfo_[1].init(true, mainRand_);   // FUN_10009340 x2
  reset(nullptr);
  reset(&p);
}

// FUN_1005d3a0. rand(): per copy two osc resets (with a program: phase + PWM phase each; without: 3 + 3 each),
// then rnd1 / rnd2; afterwards two FUN_100093a0 (3 draws each with a program, 2 without).
void Voice::reset(const Patch* p) {
  using ld = long double;
  auto R = [&]() { return mainRand_ ? mainRand_->next() : 16384; };
  age_ = -1; note_ = -1; stereo_ = false; sounding_ = false;
  pan_ = 0.5f;
  const float tune = p ? p->tuneMain() : 440.f;
  frFrom_ = frTo_ = tune; frStep_ = 0.f; frPos_ = 2.f;
  noise_.reset();
  for (int u = 0; u < kUnison; u++) {
    for (int k = 0; k < 2; k++) {
      osc_[k][u].reset();
      for (int d = 0; d < (p ? 2 : 6); d++) R();   // phases, overwritten by the note-on of an idle voice
    }
    fac_[u] = uniGL_[u] = uniGR_[u] = 1.f;
    rnd1_[u] = float(((ld)R() * (ld)6.10370189e-05f - 1.0L) * (ld)0.000833333354f);
    rnd2_[u] = float((ld)R() * (ld)6.10370189e-05f - 1.0L);
  }
  lfo_[0].reset(p, mainRand_); lfo_[1].reset(p, mainRand_);   // FUN_100093a0 x2
  env_.reset();
  menv_[0].reset(); menv_[1].reset();
  mval_[0] = mval_[1] = 0.f; prevLfo2_ = 0.f;
  for (auto& f : filt_) f.reset();   // FUN_10007310
  velocity_r_ = randAmp_ = vgTarget_ = vgCur_ = 1.f;
  penvState_ = 0; penv_ = 0.f;
  mix_ = 0.f;   // 1005d213
}

void Voice::noteOn(const Patch& p, int note, float vel, double freq, const Voice* prev) {
  const bool alreadySounding = sounding_;
  note_ = note;
  age_ = -1;
  envS_ = p.ampEnv(); envS_.update(sr_);
  using ld = long double;
  auto R = [&]() { return mainRand_ ? mainRand_->next() : 16384; };
  auto skip = [&](int k) { if (mainRand_) mainRand_->skip(k); };
  const uint32_t target = hzToInc(freq, sr_);
  // glide (1006426b): samples = ftol(ms * sr * 0.001 + .5), active if > 10 and a source voice exists
  const uint32_t gs = uint32_t((int64_t)((long double)p.glideMs() * sr_ * 0.001L + 0.5L));
  const bool canGlide = gs > 10 && !(alreadySounding && prev != this);
  if (canGlide && prev) {
    uint32_t from = prev->osc_[0][0].increment();
    if (!from) from = 1;
    long double o = std::fabs((double)(std::log((long double)target / (long double)from) / (long double)p.lnOctave()));
    long double k = 1.0L;
    const int mode = p.glideMode();
    if (mode >= 1 && mode <= 6) {
      const int m = (mode - 1) % 3;
      const long double oc = o < 0.001L ? 0.001L : o;   // clipped for the 1/o forms
      k = m == 0 ? o : m == 1 ? 1.0L / oc : oc + 1.0L / oc;
      if (mode > 3) k += 1.0L;
    }
    const uint32_t samples = uint32_t((int64_t)((long double)gs * k + 0.5L));
    osc_[0][0].setIncrement(from);
    osc_[0][0].glideTo(target, samples);
    if (samples != 0) {   // 1006450b: frequency ramp from the source voice's current point
      frStep_ = float(1.0L / (long double)(float)samples);
      frFrom_ = prev->frPos_ >= 1.f ? prev->frTo_
                                    : float(((long double)prev->frTo_ - prev->frFrom_) * prev->frPos_ + prev->frFrom_);
      frPos_ = 0.f;
    } else { frPos_ = 2.f; frFrom_ = float(freq); }
  } else {
    osc_[0][0].setIncrement(target);
    osc_[0][0].stopGlide();
    frPos_ = 2.f; frFrom_ = float(freq);
  }
  frTo_ = float(freq);
  offset_ = pitchOffset(p, note);
  for (int u = 0; u < kUnison; u++)
    for (int k = 0; k < 2; k++) {
      osc_[k][u].setWave(Wave(p.wave(k)));
      if (!alreadySounding) osc_[k][u].resetExtra();   // a re-struck voice keeps its pitch-modulation ramp (+0x14)
    }
  // envelope key tracking (100640ab): O^((ln(f/tune)/[0x235c] - ref/12) * 2*kt)
  {
    using ld = long double;
    const Patch::PitchEnv pe = p.pitchEnv(sr_);
    const ld x = std::log((ld)freq / (ld)p.tuneMain()) / (ld)p.lnOctave() - (ld)pe.keyRef * (ld)(1.0f / 12.0f);
    envSpeed_ = float(std::pow((ld)p.octaveRatio(), x * ((ld)pe.keyTrack + pe.keyTrack)));
    // pitch envelope (10064100): idle voice starts at the start ratio, a sounding one returns to it first
    // mode >= 2 (legato) keeps a sounding voice's pitch envelope, clamped to its attack..sustain states (100641c7)
    if (alreadySounding) {
      if (p.voiceMode() < 2) penvState_ = 1;
      else if (penvState_ > 7 || penvState_ < 2) penvState_ = 2;
    }
    else { penv_ = p.staleDerived() ? p.f(0x2310) : pe.startR; penvState_ = 2; mix_ = p.f(0x20f8); }   // 1006410c
  }
  // amp envelope (0x2970): retriggered, except a sounding legato voice whose envelope has not been released
  // (FUN_10005080(2): Release, FastRelease or Off)
  if (!(alreadySounding && p.voiceMode() >= 2) || env_.state() == Envelope::Release ||
      env_.state() == Envelope::FastRelease || env_.state() == Envelope::Off)
    env_.noteOn(envS_, false);
  // filter envelopes (+0x1cac, +0x1ed4, +0x20fc, +0x2324; arg 1: a sounding envelope fades to 0 first), same
  // legato rule as the amp envelope. Voice modes >= 2 never trigger the right-channel ones (10064166 / 100641c7).
  {
    for (int k = 0; k < 4; k++) {
      Filter& f = filt_[k];
      if (k >= 2 && p.voiceMode() >= 2) continue;
      const EnvelopeSettings fs = f.envSettings(p);
      const Envelope::State fst = f.env().state();
      if (!(alreadySounding && p.voiceMode() >= 2) || fst == Envelope::Release || fst == Envelope::FastRelease ||
          fst == Envelope::Off)
        f.env().noteOn(fs, true);
    }
    // mod envelopes (+0x2990 / +0x29b0, program blocks 0x2450 / 0x24b0): same rule as filter 1's envelopes
    for (int k = 0; k < 2; k++) {
      EnvelopeSettings ms = EnvelopeSettings::fromProgram(p.data(), k ? 0x24b0 : 0x2450);
      ms.update(sr_);
      const Envelope::State st = menv_[k].state();
      if (!(alreadySounding && p.voiceMode() >= 2) || st == Envelope::Release || st == Envelope::FastRelease ||
          st == Envelope::Off)
        menv_[k].noteOn(ms, true);
    }
  }
  // 10063e41: random amp factor, velocity gain
  velocity_r_ = vel;
  randAmp_ = float(std::pow(10.0L, ((ld)R() * (ld)6.103515625e-05f - 1.0L) * (ld)p.randomAmp() * (ld)0.05f));
  // phase inits (FUN_100103b0 / FUN_10010440): ftol(((r*2^-14 - 1)*rand*0.5 + phase) * 2^32 + 0.5)
  auto phase = [&](float ph, float rnd) {
    const ld x = (((ld)R() * (ld)6.103515625e-05f - 1.0L) * (ld)rnd * (ld)0.5f + (ld)ph) * 4294967296.0L + 0.5L;
    return uint32_t((int64_t)x);
  };
  if (!alreadySounding) {
    vgTarget_ = vgCur_ = float((ld)randAmp_ * velocityGain(velocity_r_, p.velocitySens()));
    // pan (10063f0a): p = (r*2^-15 - .5)*RandomPan + .5 (+ key pan, clamped); gains (1-p)*g, p*g, g = 2/sqrt(2-4p(1-p))
    ld pp = ((ld)R() * (ld)3.05175781e-05f - (ld)0.5f) * (ld)p.randomPan() + (ld)0.5f;
    pan_ = float(pp);
    if (std::fabs(p.keyPan()) > 0.001f) {   // key pan from the note frequency, clamped to [0, 1]
      pp += (std::log((ld)freq / (ld)p.tuneMain()) / (ld)p.lnOctave() - (ld)p.f(0x2364) * (ld)0.0833333358f) *
            (ld)p.keyPan();
      if (pp < 0.0L) pp = 0.0L; else if (pp > 1.0L) pp = 1.0L;
    }
    const ld a = 1.0L - pp;
    const float g = float(2.0L / std::sqrt(2.0L - a * pp * 4.0L));
    panL_ = float(a * g); panR_ = float((ld)g * pp);
    for (int u = 0; u < kUnison; u++) {   // 10063fe6: osc1, osc2, pwm1, pwm2 per copy
      osc_[0][u].setPhase(phase(p.oscPhase(), p.oscPhaseRand()));
      osc_[1][u].setPhase(phase(p.oscPhase(), p.oscPhaseRand()));
      osc_[0][u].setPwmPhase(phase(p.pwmPhase(), p.pwmPhaseRand()));
      osc_[1][u].setPwmPhase(phase(p.pwmPhase(), p.pwmPhaseRand()));
    }
  } else {   // 1006401f: re-strike, phases only with the retrigger switches
    if (p.oscRetrigger())
      for (int u = 0; u < kUnison; u++)
        for (int k = 0; k < 2; k++) osc_[k][u].setPhase(phase(p.oscPhase(), p.oscPhaseRand()));
    if (p.pwmRetrigger())
      for (int u = 0; u < kUnison; u++)
        for (int k = 0; k < 2; k++) osc_[k][u].setPwmPhase(phase(p.pwmPhase(), p.pwmPhaseRand()));
  }
  // 10064089: LFO retrigger (0x2278) only decides for a re-struck voice; a new voice always resets its LFOs
  // (1006401d jumps straight to the reset at 10064093)
  if (!alreadySounding || p.i(0x2278)) { lfo_[0].reset(&p, mainRand_); lfo_[1].reset(&p, mainRand_); }
  sounding_ = true;
}

// 1005ee00: per-block pitch envelope (a frequency ratio); returns the factor applied to the pitch multiplier
float Voice::pitchEnvFactor(const Patch& p, int n, float speed) {
  using ld = long double;
  const Patch::PitchEnv e = p.pitchEnv(sr_);
  if (!e.on) return 1.f;
  const float dt = float((ld)speed * envSpeed_);    // [esp+0x84] (mod-matrix pitch env speed) * key tracking
  const float fn = float(n);
  switch (penvState_) {
    case 0: penv_ = 0.f; break;
    case 1: {   // back to the start ratio within 2 ms
      const ld r = (ld)dt * fn / ((ld)(float)sr_ * (ld)0.002f);
      if (!((ld)penv_ > e.startR)) { const ld v = r + penv_; penv_ = float(v); if (!(v < e.startR)) { penv_ = e.startR; penvState_ = 2; } }
      else { const ld v = (ld)penv_ - r; penv_ = float(v); if (!(v > e.startR)) { penv_ = e.startR; penvState_ = 2; } }
      break;
    }
    case 2: {   // attack (1005eedf): linear in ratio, start -> peak
      const ld rate = e.attackRate;
      if ((ld)e.peakR > e.startR) {
        ld inc;
        if ((ld)penv_ < e.startR) inc = (((ld)e.startR - penv_) + 1.0L) * rate * dt * fn / ((ld)e.peakR - e.startR);
        else inc = (ld)dt * rate * fn;
        penv_ = float(inc + penv_);
        if (!((ld)penv_ < e.peakR)) { penv_ = e.peakR; penvState_ = e.susR > e.peakR ? 6 : 5; }
      } else {   // falling attack; note the original adds the step twice here
        ld inc;
        if ((ld)penv_ > e.startR)
          inc = (((ld)penv_ - e.startR) + 1.0L) * dt * rate * fn / (((ld)e.startR - e.peakR) + (ld)0.001f);
        else inc = (ld)dt * rate * fn;
        penv_ = float(inc + penv_);
        const ld v = (ld)dt * rate * fn + penv_;
        penv_ = float(v);
        if (!(v > e.peakR)) { penv_ = e.peakR; penvState_ = e.susR > e.peakR ? 6 : 5; }
      }
      break;
    }
    case 5: case 6: {
      const ld v = std::pow((ld)e.decayCoef, (ld)dt * fn) * penv_;
      penv_ = float(v);
      if (penvState_ == 5 ? !(v > e.susR) : !(v < e.susR)) { penv_ = e.susR; penvState_ = 7; }
      break;
    }
    case 7: penv_ = e.susR; break;
    case 8: {
      const ld v = std::pow((ld)e.relCoef, (ld)dt * fn) * penv_;
      penv_ = float(v);
      if (v < (ld)9.99999975e-05f) { penv_ = 0.f; penvState_ = 0; }
      else if (v > 1048576.0L) penv_ = 1048576.f;
      break;
    }
    default: break;
  }
  float r = penv_;
  if (e.velSens > 0.001f) r = float(std::pow((ld)r, ((ld)velocity_r_ - 1.0L) * e.velSens + 1.0L));
  else if (e.velSens < -0.001f) r = float(std::pow((ld)r, (ld)velocity_r_ * e.velSens + 1.0L));
  return r;
}

// 100645a0: age 0, releases the envelopes (amp: arg 0; filter / mod envelopes: arg 1 = from the current x);
// the pitch envelope always goes to its release state
void Voice::noteOff(const Patch& p) {
  age_ = 0;
  env_.noteOff(envS_, false);
  for (auto& f : filt_) f.env().noteOff(f.envSettings(p), true);
  for (int k = 0; k < 2; k++) {
    EnvelopeSettings ms = EnvelopeSettings::fromProgram(p.data(), k ? 0x24b0 : 0x2450);
    ms.update(sr_);
    menv_[k].noteOff(ms, true);
  }
  penvState_ = 8;
}

namespace {
using ld = long double;
inline float pf(const Patch& p, int o) { return p.f(o); }
inline int pi(const Patch& p, int o) { return p.i(o); }
// mod-matrix "amp" factor for unipolar sources (1005d630): d > 0: k = 10^(-3d), (1-k)v + k; else k = 10^(3d),
// (1-v)(1-k) + k; multiplied into acc (float store)
inline float depthMul(float acc, float d, float v) {
  if (d > 0.f) { const ld k = std::pow(10.0L, (ld)d * (ld)-3.0f); return float(((1.0L - k) * (ld)v + k) * (ld)acc); }
  const ld k = std::pow(10.0L, (ld)d * (ld)3.0f);
  return float(((1.0L - (ld)v) * (1.0L - k) + k) * (ld)acc);
}
inline uint32_t ftolU(ld v) { return uint32_t((uint64_t)(int64_t)v); }
// XY slot s target / depth, CC k slot s
inline int xT(const Patch& p, int s) { return pi(p, 0x23b8 + 4 * s); }
inline float xD(const Patch& p, int s) { return pf(p, 0x23a8 + 4 * s); }
inline int yT(const Patch& p, int s) { return pi(p, 0x23dc + 4 * s); }
inline float yD(const Patch& p, int s) { return pf(p, 0x23cc + 4 * s); }
inline int cT(const Patch& p, int k, int s) { return pi(p, 0x2780 + 0x24 * k + 4 * s); }
inline float cD(const Patch& p, int k, int s) { return pf(p, 0x2770 + 0x24 * k + 4 * s); }
}  // namespace

bool Voice::render(const Patch& p, float* outL, float* outR, int n, const VoiceMod& vm) {
  if (age_ >= 0) age_ += n;                  // 1005d5ef
  const float at = vm.aftertouch;
  const bool pedal = vm.pedal;
  static const float kZero[6] = {};
  const float* CC = vm.cc ? vm.cc : kZero;
  offset_ = pitchOffset(p, note_, vm.pitch);   // 1000d981: recomputed every chunk (C argument)
  envS_ = p.ampEnv(); envS_.update(sr_);   // the original recomputes coefficients every call
  const ld O = p.octaveRatio();
  const float fn = float(n);
  // --- 1. XY depth factor (1005d616): M1/M2 target 28 (previous chunk's M values), CC target 28
  float X = vm.x, Y = vm.y;
  {
    float f = 1.f;
    for (int s = 0; s < 4; s++) {
      if (pi(p, 0x24a0 + 4 * s) == 28) f = depthMul(f, pf(p, 0x2490 + 4 * s), mval_[0]);
      if (pi(p, 0x2500 + 4 * s) == 28) f = depthMul(f, pf(p, 0x24f0 + 4 * s), mval_[1]);
      for (int k = 0; k < 6; k++) if (cT(p, k, s) == 28) f = depthMul(f, cD(p, k, s), CC[k]);
    }
    X = float((ld)f * X); Y = float((ld)f * Y);
    if (X > 2.f) X = 2.f; else if (X < -2.f) X = -2.f;
    if (Y > 2.f) Y = 2.f; else if (Y < -2.f) Y = -2.f;
  }
  // --- 2. envelope speeds (1005dac8): XY 28..31 / CC 29..32 -> amp, filter, mod, pitch; 2^(2s), 1 if s == 0
  float spAmp, spFilt, spMod, spPitch;
  {
    ld sA = 0, sF = 0, sM = 0, sP = 0;
    auto add = [&](int t, int base, ld v) {
      if (t == base) sA += v; else if (t == base + 1) sF += v; else if (t == base + 2) sM += v; else if (t == base + 3) sP += v;
    };
    for (int s = 0; s < 4; s++) {
      if (xT(p, s)) add(xT(p, s), 28, (ld)X * (ld)xD(p, s));
      if (yT(p, s)) add(yT(p, s), 28, (ld)Y * (ld)yD(p, s));
      for (int k = 0; k < 6; k++) if (cT(p, k, s)) add(cT(p, k, s), 29, (ld)cD(p, k, s) * (ld)CC[k]);
    }
    auto fac = [&](ld sum, bool useLd) {
      const float f = float(sum);
      if (useLd ? sum == 0.0L : f == 0.f) return 1.f;
      return float(std::pow(2.0L, (ld)f + (ld)f));
    };
    spAmp = fac(sA, true); spFilt = fac(sF, false); spMod = fac(sM, false); spPitch = fac(sP, false);
  }
  // --- 3. mod envelopes (1005de66): block step at the mod env speed, velocity sensitivity, XY / CC depth
  float m1, m2;
  {
    float m[2];
    for (int k = 0; k < 2; k++) {
      EnvelopeSettings ms = EnvelopeSettings::fromProgram(p.data(), k ? 0x24b0 : 0x2450);
      ms.update(sr_);
      m[k] = menv_[k].processBlock(ms, n, spMod, pedal);
      const float vs = pf(p, k ? 0x2514 : 0x2510);
      if (vs > 0.001f) m[k] = float(std::pow((ld)velocity_r_, (ld)vs + (ld)vs) * (ld)m[k]);
      else if (vs < -0.001f) m[k] = float(((ld)velocity_r_ * (ld)vs + 1.0L) * (ld)m[k]);
    }
    auto dep = [&](int t, ld v) {
      if (t == 26) m[0] = float((v + 1.0L) * (ld)m[0]);
      else if (t == 27) m[1] = float((v + 1.0L) * (ld)m[1]);
    };
    for (int s = 0; s < 4; s++) {
      dep(xT(p, s), (ld)X * (ld)xD(p, s));
      dep(yT(p, s), (ld)Y * (ld)yD(p, s));
      for (int k = 0; k < 6; k++) dep(cT(p, k, s), (ld)cD(p, k, s) * (ld)CC[k]);
    }
    m1 = m[0]; m2 = m[1];
  }
  // --- 4. LFO depth / speed (1005df52): M 20/21/18/19, CC 10/11/8/9 -> depth 2^(3s), speed 2^(2s)
  float A90, A70, A4c, A2c;
  {
    ld d1 = 0, d2 = 0, s1 = 0, s2 = 0;
    auto add = [&](int t, int b, ld v) {   // b: target of "LFO 1 speed"
      if (t == b + 2) d1 += v; else if (t == b + 3) d2 += v; else if (t == b) s1 += v; else if (t == b + 1) s2 += v;
    };
    for (int s = 0; s < 4; s++) {
      if (pi(p, 0x24a0 + 4 * s)) add(pi(p, 0x24a0 + 4 * s), 18, (ld)m1 * (ld)pf(p, 0x2490 + 4 * s));
      if (pi(p, 0x2500 + 4 * s)) add(pi(p, 0x2500 + 4 * s), 18, (ld)m2 * (ld)pf(p, 0x24f0 + 4 * s));
      for (int k = 0; k < 6; k++) if (cT(p, k, s)) add(cT(p, k, s), 8, (ld)cD(p, k, s) * (ld)CC[k]);
    }
    const float fd1 = float(d1), fd2 = float(d2), fs1 = float(s1), fs2 = float(s2);
    A90 = std::fabs(d1) > (ld)0.001f ? float(std::pow(2.0L, (ld)fd1 * (ld)3.0f)) : 1.f;
    A70 = std::fabs(fd2) > 0.001f ? float(std::pow(2.0L, (ld)fd2 * (ld)3.0f)) : 1.f;
    A4c = std::fabs(fs1) > 0.001f ? float(std::pow(2.0L, (ld)fs1 + (ld)fs1)) : 1.f;
    A2c = std::fabs(fs2) > 0.001f ? float(std::pow(2.0L, (ld)fs2 + (ld)fs2)) : 1.f;
  }
  // --- 5. per-note LFOs (1005e4fb), XY targets 10 / 11 (LFO depth: pitch scale and pan / value factor)
  float lfo1 = vm.lfo1, lfo2 = vm.lfo2, pitch1 = vm.pitch1, pitch2 = vm.pitch2, pan1 = vm.pan1, pan2 = vm.pan2;
  {
    const int mode1 = pi(p, 0x2158), mode2 = pi(p, 0x217c);
    auto xySum = [&](int t) {
      ld v = 0;
      for (int s = 0; s < 4; s++) {
        if (xT(p, s) == t) v += (ld)X * (ld)xD(p, s);
        if (yT(p, s) == t) v += (ld)Y * (ld)yD(p, s);
      }
      return v;
    };
    auto pitchAmt = [&](float q) { const ld x = (ld)q * (ld)q; return float(x * x * (ld)24.0f); };
    // pan term: bip * P (* k) + pan, value *= k, k = 2^(4 s) when |s| > 0.005
    auto panK = [&](float& pan, float& val, ld bip, int pOff, float s, bool kFirst) {
      if (std::fabs(s) > 0.005f) {
        const ld k = std::pow(2.0L, (ld)s * (ld)4.0f);
        pan = kFirst ? float(k * (ld)pf(p, pOff) * bip + (ld)pan) : float(bip * (ld)pf(p, pOff) * k + (ld)pan);
        val = float(k * (ld)val);
      } else pan = float(bip * (ld)pf(p, pOff) + (ld)pan);
    };
    auto tickN = [&](ld e) { return int((int64_t)(e * (ld)fn + 0.5L)); };
    if (mode1 == 0) {
      const int n1 = tickN((ld)pf(p, 0x2194) * (ld)prevLfo2_ * (ld)A70 * (ld)3.0f + (ld)A4c);
      lfo1 = float(lfo_[0].tick(p, vm.ctx, n1, X, Y, mainRand_));
      if (mode2 == 0) {
        const int n2 = tickN((ld)A90 * (ld)pf(p, 0x2170) * (ld)lfo1 * (ld)3.0f + (ld)A2c);
        lfo2 = float(lfo_[1].tick(p, vm.ctx, n2, X, Y, mainRand_));
        const float p1 = pf(p, 0x216c), p2 = pf(p, 0x2190);
        const ld s10 = xySum(10), s11 = xySum(11);
        const float f10 = float(s10), f11 = float(s11);
        if ((ld)p2 + (ld)p1 > 0.0L) {
          float a1 = pitchAmt(p1), a2 = pitchAmt(p2);
          if (std::fabs(s10) > (ld)0.005f) a1 = float(std::pow(O, (ld)f10 + (ld)f10) * (ld)a1);
          if (std::fabs(f11) > 0.005f) a2 = float(std::pow(O, (ld)f11 + (ld)f11) * (ld)a2);
          const ld b1 = (ld)lfo1 + (ld)lfo1 - 1.0L, b2 = (ld)lfo2 + (ld)lfo2 - 1.0L;
          pitch1 = float(b1 * (ld)a1 + (ld)pitch1);
          pitch2 = float(b2 * (ld)a2 + (ld)pitch2);
          panK(pan1, lfo1, (ld)float(b1), 0x23f8, f10, false);
          panK(pan2, lfo2, (ld)float(b2), 0x23fc, f11, false);
        } else {
          panK(pan1, lfo1, (ld)lfo1 + (ld)lfo1 - 1.0L, 0x23f8, f10, false);
          panK(pan2, lfo2, (ld)lfo2 + (ld)lfo2 - 1.0L, 0x23fc, f11, false);
        }
      } else {
        const float p1 = pf(p, 0x216c);
        const ld s10 = xySum(10);
        const float f10 = float(s10);
        if (p1 > 0.f) {
          float a1 = pitchAmt(p1);
          if (std::fabs(s10) > (ld)0.005f) a1 = float(std::pow(O, (ld)f10 * (ld)4.0f) * (ld)a1);
          const ld b1 = (ld)lfo1 + (ld)lfo1 - 1.0L;
          pitch1 = float(b1 * (ld)a1 + (ld)pitch1);
          panK(pan1, lfo1, (ld)float(b1), 0x23f8, f10, false);
        } else panK(pan1, lfo1, (ld)lfo1 + (ld)lfo1 - 1.0L, 0x23f8, f10, false);
      }
    } else if (mode2 == 0) {
      const int n2 = tickN((ld)A90 * (ld)pf(p, 0x2170) * (ld)lfo1 * (ld)3.0f + (ld)A2c);
      lfo2 = float(lfo_[1].tick(p, vm.ctx, n2, X, Y, mainRand_));
      const float p2 = pf(p, 0x2190);
      const ld s11 = xySum(11);
      const float f11 = float(s11);
      if (p2 > 0.f) {
        float a2 = pitchAmt(p2);
        if (std::fabs(s11) > (ld)0.005f) a2 = float(std::pow(O, (ld)f11 * (ld)4.0f) * (ld)a2);
        const ld b2 = (ld)lfo2 + (ld)lfo2 - 1.0L;
        pitch2 = float(b2 * (ld)a2 + (ld)pitch2);
        panK(pan2, lfo2, (ld)float(b2), 0x23fc, f11, false);
      } else panK(pan2, lfo2, (ld)lfo2 + (ld)lfo2 - 1.0L, 0x23fc, f11, false);
    }
    prevLfo2_ = lfo2;   // 1005ed77
    lfo1 = float((ld)A90 * (ld)lfo1);
    lfo2 = float((ld)A70 * (ld)lfo2);
  }
  // amp envelope runs here in the original (1005edb8); its speed: [0x44] * key tracking
  const float ampSpeed = float((ld)spAmp * (ld)envSpeed_);
  const float penvF = pitchEnvFactor(p, n, spPitch);
  // FUN_100050c0 (1005ede5): a finished amp envelope ends the voice before anything is rendered
  if (!env_.process(envS_, envBuf_, n, ampSpeed, pedal)) return false;
  // --- 6. mod matrix (1005f17f): per slot M1, M2, X, Y, CC1..6
  const int N = p.unisonCount();
  float A1 = 1.f, A2 = 1.f, AN = 1.f, NR = 0.f, PN = 0.f, P1 = 0.f, P2 = 0.f;
  uint32_t PW1 = 0, PW2 = 0;
  float PR1 = 0.f, PD1 = 0.f, PR2 = 0.f, PD2 = 0.f, C1 = 0.f, C2 = 0.f, RM = 0.f, FM = 0.f, panMod = vm.panMod;
  float DET = p.unisonDetune(), SPR = p.unisonSpread();
  if (N > 1) A1 = A2 = float(std::sqrt(1.0L / (ld)N));
  {
    const ld two32 = 4294967296.0L;
    auto acc = [](float& a, ld v) { a = float(v + (ld)a); };
    for (int s = 0; s < 4; s++) {
      for (int k = 0; k < 2; k++) {   // M1, M2
        const int t = pi(p, (k ? 0x2500 : 0x24a0) + 4 * s);
        if (!t) continue;
        // su: the M env's sustain as the original reads it back from the live program, where its coefficient update
        // (FUN_100522a0 works in place on the program's envelope block) has clamped > 0.998 to 1
        const float m = k ? m2 : m1, d = pf(p, (k ? 0x24f0 : 0x2490) + 4 * s);
        float su = pf(p, k ? 0x24e4 : 0x2484); if (su > 0.998f) su = 1.f;
        const ld md = (ld)m * (ld)d, ms = ((ld)m - (ld)su) * (ld)d;
        switch (t) {
          case 7: acc(P1, ms * (ld)48.f); break;
          case 8: acc(P2, ms * (ld)48.f); break;
          case 9: acc(PN, ms * (ld)48.f); break;
          case 4: A1 = depthMul(A1, d, m); break;
          case 5: A2 = depthMul(A2, d, m); break;
          case 6: AN = depthMul(AN, d, m); break;
          case 16: acc(panMod, ms + ms); break;
          case 10: PW1 += ftolU(two32 * md + 0.5L); break;
          case 13: PW2 += ftolU(two32 * md + 0.5L); break;
          case 12: acc(PD1, md); break;
          case 11: acc(PR1, md); break;
          case 15: acc(PD2, md); break;
          case 14: acc(PR2, md); break;
          case 1: acc(C1, ms * (ld)48.f); break;
          case 2: acc(C2, ms * (ld)48.f); break;
          case 3: acc(RM, md); break;
          case 22: acc(FM, md); break;
          case 17: acc(NR, md); break;
          case 23: acc(C1, md * (ld)24.f); break;
          case 24: acc(C2, md * (ld)24.f); break;
          case 25: acc(P1, md * (ld)24.f); break;
          case 26: acc(P2, md * (ld)24.f); break;
          case 27: acc(PN, md * (ld)24.f); break;
          case 29: {   // M2 slots use M1's depth and value here (original bug)
            const ld d1 = pf(p, 0x2490 + 4 * s);
            acc(DET, std::fabs(d1) * d1 * (ld)m1 * (ld)1200.f);
            break;
          }
          case 30: acc(SPR, md); break;
          default: break;
        }
      }
      for (int k = 0; k < 2; k++) {   // X, Y
        const int t = k ? yT(p, s) : xT(p, s);
        if (!t) continue;
        const float v = k ? Y : X, d = k ? yD(p, s) : xD(p, s);
        const ld vd = (ld)v * (ld)d;
        switch (t) {
          case 21: acc(P1, vd * (ld)24.f); break;
          case 22: acc(P2, vd * (ld)24.f); break;
          case 23: acc(PN, vd * (ld)24.f); break;
          case 18: A1 = float(std::pow(10.0L, vd * (ld)3.0f) * (ld)A1); break;
          case 19: A2 = float(std::pow(10.0L, vd * (ld)3.0f) * (ld)A2); break;
          case 20: AN = float(std::pow(10.0L, vd * (ld)3.0f) * (ld)AN); break;
          case 24: acc(FM, vd); break;
          case 25: acc(NR, vd); break;
          case 32: acc(DET, std::fabs((ld)d) * (ld)d * (ld)v * (ld)1200.f); break;
          case 33: acc(SPR, vd); break;
          default: break;
        }
      }
      for (int k = 0; k < 6; k++) {   // CC 1..6
        const int t = cT(p, k, s);
        if (!t) continue;
        const float d = cD(p, k, s), c = CC[k];
        const ld dc = (ld)d * (ld)c;
        switch (t) {
          case 21: acc(P1, dc * (ld)24.f); break;
          case 22: acc(P2, dc * (ld)24.f); break;
          case 23: acc(PN, dc * (ld)24.f); break;
          case 18: A1 = depthMul(A1, d, c); break;
          case 19: A2 = depthMul(A2, d, c); break;
          case 20: AN = depthMul(AN, d, c); break;
          case 24: acc(FM, dc); break;
          case 25: acc(NR, dc); break;
          case 33: acc(DET, std::fabs((ld)d) * (ld)c * (ld)d * (ld)1200.f); break;
          case 34: acc(SPR, dc); break;
          default: break;
        }
      }
    }
  }
  unisonFactors(p, N, DET);
  const float P1f = std::fabs(P1) > 0.001f ? float(std::pow(O, (ld)P1 * (ld)(1.0f / 12.0f))) : 1.f;
  // 10060f10: M = O^((A90 pitch1 + A70 pitch2 + C) / 12) * pitch envelope
  const float M = float(std::pow(O, ((ld)A90 * (ld)pitch1 + (ld)A70 * (ld)pitch2 + (ld)offset_) *
                                        (ld)(1.0f / 12.0f)) * (ld)penvF);
  float S = SPR;
  if (S > 1.f) S = 1.f; else if (S < -1.f) S = -1.f;
  const bool stereo = N >= 2 && !(S == 0.f && !stereo_);   // [esp+0x13]
  const float invn = float(1.0L / (ld)(float)n);
  // noise first (10060fb3): mono -> the voice buffer (oscs add to it); stereo unison -> own buffer, panned later
  Oscillator& o10 = osc_[0][0];
  const bool noise = p.noiseAmp() > 0.f && rand_;
  if (noise) {
    const ld F = std::pow((ld)p.octaveRatio(), ((ld)PN + (ld)p.noiseTranspose()) * (ld)(1.0f / 12.0f));
    const float Ff = float(F);
    auto hz = [&](uint32_t inc) { return float((ld)sr_ * (ld)inc * (1.0L / 4294967296.0L) * (ld)Ff); };
    noise_.setFrequency(hz(o10.increment()));
    if (o10.gliding()) noise_.glideTo(hz(o10.glideTarget()), o10.glideRemaining());
    noise_.render(p, *rand_, sr_, stereo ? noiseBuf_ : buf_, n, M, at, AN, NR);
  }
  if (!noise || stereo) for (int i = 0; i < n; i++) buf_[i] = 0.f;

  // oscillators (10061190..10061a12). osc mix (0x2844): 0 normal, 1 hardsync (osc 1 master -> osc 2),
  // 2 FM (osc 1 silent modulator -> osc 2)
  // aftertouch (100610d8..10061221): osc level factor (dB at full pressure, like velocity sensitivity) and
  // afterpitch per oscillator
  float atLevel = 1.f;
  {
    const float dB = p.oscAftertouch();
    if (dB > 0.01f) atLevel = float(std::pow(10.0L, ((ld)at - 1.0L) * (ld)dB * (ld)0.05f));
    else if (dB < -0.01f) atLevel = float(std::pow(10.0L, (ld)at * (ld)dB * (ld)0.05f));
  }
  float Mk[2];
  for (int k = 0; k < 2; k++) {   // 10061198: osc 1 also takes the matrix pitch factor (osc 2's goes into its increment)
    const float ap = p.afterpitch(k);
    const ld f = std::fabs(ap) > 0.01f ? std::pow((ld)p.octaveRatio(), (ld)at * (ld)ap * (ld)0.0833333358f) : 1.0L;
    Mk[k] = k == 0 ? float((ld)P1f * f * (ld)M) : float(f * (ld)M);
  }
  // pulse width / PWM inputs (10061140): matrix + manager array
  PW1 += uint32_t(vm.pw[0]); PR1 = float((ld)PR1 + vm.pwf[1]); PW2 += uint32_t(vm.pw[3]);
  PD1 = float((ld)PD1 + vm.pwf[2]); PR2 = float((ld)PR2 + vm.pwf[4]); PD2 = float((ld)PD2 + vm.pwf[5]);
  const int mix = p.oscMix();
  int32_t syncBuf[128];
  float fmBuf[129];
  auto renderOsc = [&](Oscillator& o, int k, float m, float* dst) {
    o.setPitchMultiplier(m);
    o.setUserTable(&p.userTable(k));
    OscIO io; io.out = dst; io.sampleRate = sr_;
    if (mix == 1) { if (k == 0) io.syncOut = syncBuf; else io.syncIn = syncBuf; }
    else if (mix == 2) { if (k == 0) { io.out = nullptr; io.modOut = fmBuf; } else io.modIn = fmBuf; }
    o.render(io, n);
  };
  for (int k = 0; k < 2; k++) {
    Oscillator& o = osc_[k][0];
    o.setLevel(float((ld)(k ? A2 : A1) * p.oscAmp(k) * (ld)atLevel));
    {   // 10061249: PW + offset, depth (d + mod) * 0.5, rate: mod > 0 ? (16 - r) * mod + r : (mod + 1) * r
      const uint32_t pw = k ? PW2 : PW1;
      const float pd = k ? PD2 : PD1, pr = k ? PR2 : PR1, rate = p.pwmRate(k);
      o.setPulseWidth(p.pulseWidth(k) + pw);
      const ld hz = pr > 0.f ? ((ld)16.f - (ld)rate) * (ld)pr + (ld)rate : ((ld)pr + 1.0L) * (ld)rate;
      o.setPwm(hzToInc(hz, sr_), float(((ld)pd + (ld)p.pwmDepth(k)) * (ld)0.5f));
    }
    if (k == 1) {   // osc 2 follows osc 1's base (after osc 1's block) and glides along with it
      o.setIncrement(osc2Increment(p, o10.increment(), P2));
      if (o10.gliding()) o.glideTo(osc2Increment(p, o10.glideTarget(), P2), o10.glideRemaining());
      else o.stopGlide();
    }
    for (int u = 1; u < N; u++) osc_[k][u].copySettingsFrom(o);
    renderOsc(o, k, float((ld)Mk[k] * fac_[0]), buf_);
  }
  for (int u = 1; u < N; u++) {
    float* dst = buf_;
    if (stereo) { dst = uniBuf_[u]; for (int i = 0; i < n; i++) dst[i] = 0.f; }
    renderOsc(osc_[0][u], 0, mix == 0 ? float((ld)Mk[0] * fac_[u]) : Mk[0], dst);
    osc_[1][u].setIncrement(osc2Increment(p, osc_[0][u].increment(), P2));
    renderOsc(osc_[1][u], 1, mix == 0 ? float((ld)Mk[1] * fac_[u]) : Mk[1], dst);
  }

  // pan (10061a19): position p (+ key pan / mod inputs: TODO), constant-power gains, ramped over the block
  // 10061a19: frequency ramp, then key pan: + kp * (ln(M/tune * f)/[0x235c] - ref/12)
  float fr;
  if (frPos_ < 1.f) {
    const ld q = (ld)(float)n * frStep_ + frPos_; frPos_ = float(q);
    if (!(q < 1.0L)) frPos_ = 1.f;
    fr = float(((ld)frTo_ - frFrom_) * frPos_ + frFrom_);
  } else { fr = frTo_; frFrom_ = frTo_; frPos_ = 1.f; }
  ld pp = pan_;
  {
    const float kp = p.keyPan();
    if (std::fabs(kp) > 0.001f)
      pp += (std::log((ld)M / (ld)p.tuneMain() * (ld)fr) / (ld)p.lnOctave() - (ld)p.f(0x2364) * (ld)0.0833333358f) * (ld)kp;
  }
  pp += (ld)A90 * (ld)pan1 + (ld)A70 * (ld)pan2;   // 10061ac1: LFO pan, then the matrix pan
  pp += (ld)panMod;
  if (pp < 0.0L) pp = 0.0L; else if (pp > 1.0L) pp = 1.0L;
  const ld pa = 1.0L - pp;
  const ld pg = 2.0L / std::sqrt(2.0L - pa * pp * 4.0L);
  const float gL = float(pa * pg);
  const ld gR = pg * pp;
  const float stepL = float(((ld)gL - panL_) * (ld)invn);
  const float stepR = float((gR - panR_) * (ld)invn);
  if (stereo) {   // 10061b6f: spread the unison copies around p, constant-power pan each into L/R
    if (!noise) { panL_ = gL; panR_ = float(gR); }
    stereo_ = true;
    const float wS = float((pp >= 0.5L ? pa : pp) * (ld)S);
    const float P = p.unisonPanRand();
    const ld oneMinusP = 1.0L - (ld)P;
    const float st = float(2.0L / (ld)(N - 1));
    float pos[kUnison];
    for (int k = 0; k < N; k++)
      pos[k] = float((((ld)k * st - 1.0L) * oneMinusP + (ld)P * rnd2_[k]) * (ld)wS + pp);
    std::swap(pos[0], pos[N >> 1]);
    for (int k = 0; k < N; k++) {
      const ld a = 1.0L - (ld)pos[k];
      const ld g = 2.0L / std::sqrt(2.0L - a * pos[k] * 4.0L);
      const float sL = float((a * g - uniGL_[k]) * (ld)invn);
      const float sR = float((g * pos[k] - uniGR_[k]) * (ld)invn);
      ld gl = uniGL_[k], gr = uniGR_[k];
      if (k == 0) {
        for (int i = 0; i < n; i++) {
          gl += sL; gr += sR;
          bufR_[i] = float(gr * buf_[i]);
          buf_[i] = float(gl * buf_[i]);
        }
      } else {
        const float* U = uniBuf_[k];
        for (int i = 0; i < n; i++) {
          gl += sL; gr += sR;
          buf_[i] = float(gl * U[i] + buf_[i]);
          bufR_[i] = float(gr * U[i] + bufR_[i]);
        }
      }
      uniGL_[k] = float(gl); uniGR_[k] = float(gr);
    }
    if (noise) {
      ld gl = panL_, gr = panR_;
      for (int i = 0; i < n; i++) {
        gl += stepL; gr += stepR;
        buf_[i] = float(gl * noiseBuf_[i] + buf_[i]);
        bufR_[i] = float(gr * noiseBuf_[i] + bufR_[i]);
      }
      panL_ = float(gl); panR_ = float(gr);
    }
  }

  // velocity gain target (10061e60), then per-voice distortion before the filters (mode 2 / 3, 10061e9d): the amp
  // envelope and velocity gain are applied here instead of in the output stage
  vgTarget_ = float((ld)velocityGain(velocity_r_, p.velocitySens()) * (ld)randAmp_);
  static const float kC = float(1.0L - (ld)0.998f);
  const int dType = p.i(0x233c), dMode = p.i(0x2340);
  const bool distPre = dType != 0 && (dMode == 2 || dMode == 3), distPost = dType != 0 && dMode == 1;
  bool envLow = false;   // [esp+0x1b]: some amp envelope sample < 1/16 (those get faded: x * env * 16)
  auto ampStage = [&]() {   // 10061ec4 / 10063524: x = x * env * velocity gain in place
    const bool smooth = std::fabs((ld)vgTarget_ - (ld)vgCur_) > (ld)9.99999975e-06f;
    if (!smooth) vgCur_ = vgTarget_;
    for (int i = 0; i < n; i++) {
      ld g = vgCur_;
      if (smooth) { g = (ld)kC * (ld)vgTarget_ + (ld)0.998f * (ld)vgCur_; vgCur_ = float(g); }
      buf_[i] = float(g * (ld)envBuf_[i] * (ld)buf_[i]);
      if (stereo) bufR_[i] = float(g * (ld)envBuf_[i] * (ld)bufR_[i]);
      if (envBuf_[i] < 0.0625f) envLow = true;
    }
  };
  auto distort = [&]() {
    dist_[0].process(p, sr_, buf_, nullptr, n, CC, X, Y, false);
    if (stereo) dist_[1].process(p, sr_, bufR_, nullptr, n, CC, X, Y, false);
  };
  if (distPre) { ampStage(); distort(); }

  // filters. F double (0x2100): 0 = filter 1 only; 1 = parallel, crossfaded by the mix ramp in the output loop
  // (10062126); 2 = serial (10062c61), with input of the stage being skipped added back (x8) on the mono / left
  // channel when the mix ramp is off 0.5. Filter 2 adds 2 * split octaves to its cutoff.
  const int fdouble = p.i(0x2100);
  float mixStep = 0.f;
  {
    FilterInputs fi;
    fi.velocity = velocity_r_; fi.aftertouch = at; fi.envSpeed = envSpeed_; fi.pedal = pedal;
    fi.keyFreq = fr; fi.keyMul = M;
    fi.envSpeed = float((ld)spFilt * (ld)envSpeed_);
    fi.resMod = RM; fi.lfo1 = lfo1; fi.lfo2 = lfo2; fi.x = X; fi.y = Y; fi.cc = CC;
    const float inv = float(1.0L / (ld)(float)n);   // param_35
    // mix target (100620ed): filter-mix mod m clamped to [-1, 1]: m > 0 ? mix + (1 - mix) * m : (m + 1) * mix
    ld mm = FM;
    if (mm > 1.0L) mm = 1.0L; else if (mm < -1.0L) mm = -1.0L;
    const ld mix0 = p.f(0x20f8);
    const ld mixT = mm > 0.0L ? (1.0L - mix0) * mm + mix0 : (mm + 1.0L) * mix0;
    auto F = [&](int k, float* b) { fi.cutoffMod = (k & 1) ? C2 : C1; filt_[k].process(p, sr_, b, n, fi); };
    if (fdouble == 1) {
      mixStep = float((mixT - (ld)mix_) * (ld)inv);
      std::memcpy(cpL_, buf_, n * sizeof(float));
      F(0, buf_); F(1, cpL_);
      if (stereo) { std::memcpy(cpR_, bufR_, n * sizeof(float)); F(2, bufR_); F(3, cpR_); }
    } else if (fdouble == 2) {
      const float T = float(mixT);
      const float step = float(((ld)T - (ld)mix_) * (ld)inv);
      uint32_t bits; std::memcpy(&bits, &mix_, 4);
      if (bits == 0x3f000000u && T == 0.5f) {
        F(0, buf_); F(1, buf_);
        if (stereo) { F(2, bufR_); F(3, bufR_); }
      } else {
        if (mix_ > 0.5f || T > 0.5f) {   // dry input past filter 1
          std::memcpy(cpL_, buf_, n * sizeof(float));
          F(0, buf_);
          if (stereo) { std::memcpy(cpR_, bufR_, n * sizeof(float)); F(2, bufR_); }
          ld r = mix_;
          for (int i = 0; i < n; i++) {
            r += (ld)step;
            if (r > (ld)0.5f) buf_[i] = float((r - (ld)0.5f) * (ld)cpL_[i] * (ld)8.f + (ld)buf_[i]);
          }
        } else {
          F(0, buf_);
          if (stereo) F(2, bufR_);
        }
        if (mix_ < 0.5f || T < 0.5f) {   // filter 1 output past filter 2
          std::memcpy(cpL_, buf_, n * sizeof(float));
          F(1, buf_);
          if (stereo) { std::memcpy(cpR_, bufR_, n * sizeof(float)); F(3, bufR_); }
          ld r = mix_;
          for (int i = 0; i < n; i++) {
            r += (ld)step;
            if (r < (ld)0.5f) buf_[i] = float(((ld)0.5f - r) * (ld)cpL_[i] * (ld)8.f + (ld)buf_[i]);
          }
          mix_ = float(r);
        } else {
          F(1, buf_);
          if (stereo) F(3, bufR_);
          mix_ = T;
        }
      }
    } else {
      F(0, buf_);
      if (stereo) F(2, bufR_);
    }
  }
  // voice output. Without per-voice distortion (type 0 or mode 0): x * env * velocity gain (smoothed when it changes:
  // cur = (1-0.998f)*target + 0.998f*cur per sample; F double 0 / 2 keep the 80-bit gain for L / mono, 10063aa6;
  // F double 1 the stored float, 100629b0); mono voices then get the ramped pan gains.
  // With distortion: mode 1 runs the same amp stage after the filters (F double 1: on the crossfaded mix) and then the
  // distortion; modes 1-3 then fade samples whose envelope is < 1/16 (x * env * 16) before panning.
  // Output gain is applied by the plugin mix.
  auto put = [&](int i, float l, float r) { outL[i] += l; outR[i] += r; };
  const float kFade = 16.0f;   // 0x1038b210 = 1 / 0.0625
  if (dType != 0 && dMode != 0 && fdouble == 1 && distPre) {   // 10062742
    for (int i = 0; i < n; i++) {
      const ld m = (ld)mixStep + (ld)mix_; mix_ = float(m);
      const ld xl = (1.0L - m) * (ld)buf_[i] + m * (ld)cpL_[i];
      const bool fade = envBuf_[i] < 0.0625f;
      if (stereo) {
        const ld xr = (1.0L - (ld)mix_) * (ld)bufR_[i] + (ld)cpR_[i] * (ld)mix_;
        if (!envLow) { put(i, float(xl), float(xr)); continue; }
        // 10062752: the original stores R 64 frames past its slot (+0x200) and fades the stale R slot; that write runs
        // off the manager's buffer and crashes the plugin (page fault under Wine). Here R goes to its own slot.
        float l = float(xl), r = float(xr);
        if (fade) { l = float((ld)envBuf_[i] * (ld)l * (ld)kFade); r = float((ld)kFade * (ld)envBuf_[i] * (ld)r); }
        put(i, l, r);
      } else if (envLow) {
        const float gl = float((ld)stepL + (ld)panL_); panL_ = gl;
        panR_ = float((ld)stepR + (ld)panR_);
        ld v = xl;
        if (fade) v = v * (ld)envBuf_[i] * (ld)kFade;
        put(i, float((ld)gl * v), float(v * (ld)panR_));
      } else {
        const ld gl = (ld)stepL + (ld)panL_; panL_ = float(gl);
        panR_ = float((ld)stepR + (ld)panR_);
        const float v = float(xl);
        put(i, float(gl * (ld)v), float((ld)v * (ld)panR_));
      }
    }
  } else if (dType != 0 && dMode != 0) {   // F double 0 / 2 (10063517) and F double 1 mode 1 (1006239a)
    if (distPost) {
      if (fdouble == 1) {   // 100623c7: (m F2 + (1 - m) F1) * env * gain (float gain)
        const bool smooth = std::fabs((ld)vgTarget_ - (ld)vgCur_) > (ld)9.99999975e-06f;
        if (!smooth) vgCur_ = vgTarget_;
        for (int i = 0; i < n; i++) {
          if (smooth) vgCur_ = float((ld)kC * (ld)vgTarget_ + (ld)0.998f * (ld)vgCur_);
          const ld m = (ld)mixStep + (ld)mix_; mix_ = float(m);
          const ld om = 1.0L - m;
          buf_[i] = float((m * (ld)cpL_[i] + om * (ld)buf_[i]) * (ld)envBuf_[i] * (ld)vgCur_);
          if (stereo) bufR_[i] = float((m * (ld)cpR_[i] + om * (ld)bufR_[i]) * (ld)envBuf_[i] * (ld)vgCur_);
          if (envBuf_[i] < 0.0625f) envLow = true;
        }
      } else ampStage();
      distort();
    }
    for (int i = 0; i < n; i++) {   // 1006258a / 10063737
      const bool fade = envLow && envBuf_[i] < 0.0625f;
      if (stereo) {
        if (fade) {
          buf_[i] = float((ld)envBuf_[i] * (ld)buf_[i] * (ld)kFade);
          bufR_[i] = float((ld)envBuf_[i] * (ld)bufR_[i] * (ld)kFade);
        }
        put(i, buf_[i], bufR_[i]);
      } else {
        const ld gl = (ld)stepL + (ld)panL_; panL_ = float(gl);
        panR_ = float((ld)stepR + (ld)panR_);
        if (fade) buf_[i] = float((ld)envBuf_[i] * (ld)buf_[i] * (ld)kFade);
        put(i, float(gl * (ld)buf_[i]), float((ld)buf_[i] * (ld)panR_));
      }
    }
  } else {
    const bool smooth = std::fabs((ld)vgTarget_ - (ld)vgCur_) > (ld)9.99999975e-06f;
    if (!smooth) vgCur_ = vgTarget_;
    for (int i = 0; i < n; i++) {
      ld g = vgCur_;
      if (smooth) { g = (ld)kC * (ld)vgTarget_ + (ld)0.998f * (ld)vgCur_; vgCur_ = float(g); }
      if (fdouble == 1) g = vgCur_;   // 10062a0d stores the gain before using it
      float l, r;
      ld xl = buf_[i];
      if (fdouble == 1) {   // (1 - m) * F1 + m * F2, m ramped per sample (the left side uses the 80-bit m)
        const ld m = (ld)mixStep + (ld)mix_; mix_ = float(m);
        xl = (1.0L - m) * (ld)buf_[i] + m * (ld)cpL_[i];
      }
      if (stereo) {
        l = float(xl * envBuf_[i] * g);
        const ld xr = fdouble == 1 ? (1.0L - (ld)mix_) * (ld)bufR_[i] + (ld)cpR_[i] * (ld)mix_ : (ld)bufR_[i];
        r = float(xr * envBuf_[i] * (ld)vgCur_);
      } else {
        const ld v = xl * envBuf_[i] * g;
        const ld gl = (ld)stepL + panL_; panL_ = float(gl);
        panR_ = float((ld)stepR + panR_);
        l = float(v * gl); r = float(v * (ld)panR_);
      }
      put(i, l, r);
    }
  }
  mval_[0] = m1; mval_[1] = m2;   // 10063c77
  return true;
}

}  // namespace oatmeal
