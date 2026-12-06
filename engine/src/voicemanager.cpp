#include "voicemanager.h"

namespace oatmeal {

using ld = long double;

Voice* VoiceManager::newVoice(const Patch& p) {
  auto v = std::make_unique<Voice>();
  v->setSampleRate(sr_);
  v->setRand(noiseRand_, mainRand_);
  v->create(p);
  voices_.push_front(std::move(v));
  return voices_.front().get();
}

// FUN_1000df20 -> FUN_1000e0f0 (held list) -> FUN_1000dd90
void VoiceManager::stopAll() {
  voices_.clear();
  gmval_[0] = gmval_[1] = glfo2_ = 0.f;   // 1000c1f5
  gm_[0].reset(); gm_[1].reset();
  for (auto& k : keyReleased_) k = 1;
}

void VoiceManager::release(const Patch& p, int note) {
  keyReleased_[note & 0xff] = 1;
  for (auto& v : voices_) if ((v->note() & 0xff) == (note & 0xff)) v->noteOff(p);
  // 1000ddf4: no key-down voice left -> the global mod envelopes release
  for (auto& v : voices_) if (v->held()) return;
  for (int k = 0; k < 2; k++) {
    EnvelopeSettings ms = EnvelopeSettings::fromProgram(p.data(), k ? 0x24b0 : 0x2450);
    ms.update(sr_);
    gm_[k].noteOff(ms, true);
  }
}

void VoiceManager::play(const Patch& p, int note, int velocity, float detune) {
  const float vel = p.velocityCurve(velocity);
  // random freq (1000de96): semitones added to the note before the frequency is computed
  const int r = mainRand_ ? mainRand_->next() : 16384;
  const float off = float(((ld)r * (ld)6.103515625e-05f - 1.0L) * (ld)p.randomFreq() * (ld)0.00999999978f + (ld)detune);
  allocate(p, noteFrequency(p, note, off), note, vel);
}

void VoiceManager::allocate(const Patch& p, double freq, int note, float vel) {
  Voice* head = voices_.empty() ? nullptr : voices_.front().get();
  // a voice holding the same key: re-strike it
  auto found = voices_.end();
  for (auto it = voices_.begin(); it != voices_.end(); ++it)
    if ((*it)->note() == note && (*it)->held()) { found = it; break; }
  keyReleased_[note & 0xff] = 0;
  // 1000bc95: global mod envelopes retrigger, unless a key-down voice exists in voice mode 2; the global LFOs
  // restart (FUN_100093a0) when their mode is "global, reset on note" (or per note)
  {
    bool anyHeld = false;
    for (auto& v : voices_) if (v->held()) { anyHeld = true; break; }
    if (!(anyHeld && p.voiceMode() == 2))
      for (int k = 0; k < 2; k++) {
        EnvelopeSettings ms = EnvelopeSettings::fromProgram(p.data(), k ? 0x24b0 : 0x2450);
        ms.update(sr_);
        gm_[k].noteOn(ms, true);
      }
    if (!glfoInit_) { Rand r(1u); initGlobalLfos(&r); }   // ctor draws: the process's first rand() calls (seed 1)
    if (p.i(0x2158) < 2) glfo_[0].reset(&p, mainRand_);
    if (p.i(0x217c) < 2) glfo_[1].reset(&p, mainRand_);
  }
  Voice* target = nullptr;
  const Voice* prev = head;
  if (found != voices_.end()) {
    target = found->get();
    vel = float((ld)vel + (ld)target->envPosition());
    voices_.splice(voices_.begin(), voices_, found);
  } else if (p.voiceMode() == 2) {
    if (!head) { target = newVoice(p); prev = nullptr; }
    else { target = head; keyReleased_[head->note() & 0xff] = 1; prev = head; }
  } else {
    if ((int)voices_.size() < p.polyphony()) {
      target = newVoice(p);
    } else {
      auto victim = voices_.end();
      int best = 0;
      for (auto it = voices_.begin(); it != voices_.end(); ++it)
        if ((*it)->age() >= best) { best = (*it)->age(); victim = it; }
      if (victim == voices_.end()) victim = std::prev(voices_.end());
      target = victim->get();
      voices_.splice(voices_.begin(), voices_, victim);
      keyReleased_[target->note() & 0xff] = 1;
      if (target->envPosition() < 9.99999975e-05f && target != head) target->reset(&p);
    }
  }
  target->noteOn(p, note, vel, freq, prev);
  if (p.voiceMode() != 1)
    for (auto it = std::next(voices_.begin()); it != voices_.end(); ++it) {
      keyReleased_[(*it)->note() & 0xff] = 1;
      (*it)->noteOff(p);
    }
}

namespace {
inline float depthMul(float acc, float d, float v) {   // see Voice (1000c3f5)
  if (d > 0.f) { const ld k = std::pow(10.0L, (ld)d * (ld)-3.0f); return float(((1.0L - k) * (ld)v + k) * (ld)acc); }
  const ld k = std::pow(10.0L, (ld)d * (ld)3.0f);
  return float(((1.0L - (ld)v) * (1.0L - k) + k) * (ld)acc);
}
}  // namespace

// RenderVoices_block (1000c2e0): global modulation, then every voice
bool VoiceManager::render(const Patch& p, const MidiState& midi, float* outL, float* outR, int n) {
  if (!glfoInit_) { Rand r(1u); initGlobalLfos(&r); }   // ctor draws: the process's first rand() calls (seed 1)
  float X = midi.x(), Y = midi.y();
  const float* CC = midi.cc();
  auto xT = [&](int s) { return p.i(0x23b8 + 4 * s); };
  auto xD = [&](int s) { return p.f(0x23a8 + 4 * s); };
  auto yT = [&](int s) { return p.i(0x23dc + 4 * s); };
  auto yD = [&](int s) { return p.f(0x23cc + 4 * s); };
  auto cT = [&](int k, int s) { return p.i(0x2780 + 0x24 * k + 4 * s); };
  auto cD = [&](int k, int s) { return p.f(0x2770 + 0x24 * k + 4 * s); };
  if (voices_.empty()) {   // the global LFOs keep running
    glfo_[0].tick(p, ctx_, n, X, Y, mainRand_);
    glfo_[1].tick(p, ctx_, n, X, Y, mainRand_);
    return false;
  }
  // XY depth factor (previous global mod envelope values), clamp to +-2
  {
    float f = 1.f;
    for (int s = 0; s < 4; s++) {
      if (p.i(0x24a0 + 4 * s) == 28) f = depthMul(f, p.f(0x2490 + 4 * s), gmval_[0]);
      if (p.i(0x2500 + 4 * s) == 28) f = depthMul(f, p.f(0x24f0 + 4 * s), gmval_[1]);
      for (int k = 0; k < 6; k++) if (cT(k, s) == 28) f = depthMul(f, cD(k, s), CC[k]);
    }
    X = float((ld)f * X); Y = float((ld)f * Y);
    if (X > 2.f) X = 2.f; else if (X < -2.f) X = -2.f;
    if (Y > 2.f) Y = 2.f; else if (Y < -2.f) Y = -2.f;
  }
  // global mod envelopes (1000c7d8): speed (XY 30 / CC 31, float accumulator), depth (XY / CC 26 / 27)
  {
    float sp = 0.f, dep[2] = {1.f, 1.f};
    auto term = [&](int t, int spT, ld v) {
      if (t == spT) sp = float(v + (ld)sp);
      else if (t == 26) dep[0] = float((v + 1.0L) * (ld)dep[0]);
      else if (t == 27) dep[1] = float((v + 1.0L) * (ld)dep[1]);
    };
    for (int s = 0; s < 4; s++) {
      term(xT(s), 30, (ld)X * (ld)xD(s));
      term(yT(s), 30, (ld)Y * (ld)yD(s));
      for (int k = 0; k < 6; k++) term(cT(k, s), 31, (ld)cD(k, s) * (ld)CC[k]);
    }
    const float speed = sp != 0.f ? float(std::pow(2.0L, (ld)sp + (ld)sp)) : 1.f;
    for (int k = 0; k < 2; k++) {
      EnvelopeSettings ms = EnvelopeSettings::fromProgram(p.data(), k ? 0x24b0 : 0x2450);
      ms.update(sr_);
      const float m = gm_[k].processBlock(ms, n, speed, midi.pedal());
      gmval_[k] = float((ld)m * (ld)dep[k]);
    }
  }
  // global LFO speeds (M 18 / 19, CC 8 / 9), ticks (1000cd04)
  float lfo1, lfo2;
  {
    ld s1 = 0, s2 = 0;
    for (int s = 0; s < 4; s++) {
      for (int k = 0; k < 2; k++) {
        const int t = p.i((k ? 0x2500 : 0x2490 + 0x10) + 4 * s);
        const ld v = (ld)gmval_[k] * (ld)p.f((k ? 0x24f0 : 0x2490) + 4 * s);
        if (t == 18) s1 += v; else if (t == 19) s2 += v;
      }
      for (int k = 0; k < 6; k++) {
        const ld v = (ld)cD(k, s) * (ld)CC[k];
        if (cT(k, s) == 8) s1 += v; else if (cT(k, s) == 9) s2 += v;
      }
    }
    const float f1 = float(s1), f2 = float(s2);
    const float sp1 = std::fabs(s1) > (ld)0.001f ? float(std::pow(2.0L, (ld)f1 + (ld)f1)) : 1.f;
    const float sp2 = std::fabs(f2) > 0.001f ? float(std::pow(2.0L, (ld)f2 + (ld)f2)) : 1.f;
    const float fn = float(n);
    const int n1 = int((int64_t)(((ld)p.f(0x2194) * (ld)glfo2_ * (ld)3.0f + (ld)sp1) * (ld)fn + 0.5L));
    lfo1 = float(glfo_[0].tick(p, ctx_, n1, X, Y, mainRand_));
    const int n2 = int((int64_t)(((ld)lfo1 * (ld)p.f(0x2170) * (ld)3.0f + (ld)sp2) * (ld)fn + 0.5L));
    lfo2 = float(glfo_[1].tick(p, ctx_, n2, X, Y, mainRand_));
    glfo2_ = lfo2;
  }
  // global LFO pitch / pan (1000cdab): XY / CC target 10 / 11 scale pitch (O^(4s)) and pan / value (2^(4s))
  VoiceMod vm;
  const ld O = p.octaveRatio();
  auto sum = [&](int t) {
    ld v = 0;
    for (int s = 0; s < 4; s++) {
      if (xT(s) == t) v += (ld)X * (ld)xD(s);
      if (yT(s) == t) v += (ld)Y * (ld)yD(s);
      for (int k = 0; k < 6; k++) if (cT(k, s) == t) v += (ld)cD(k, s) * (ld)CC[k];
    }
    return v;
  };
  auto amt = [&](float q) { const ld x = (ld)q * (ld)q; return float(x * x * (ld)24.0f); };
  if (p.i(0x2158) > 0) {
    const float b = float((ld)lfo1 + (ld)lfo1 - 1.0L);
    float a = amt(p.f(0x216c));
    const ld sv = sum(10);
    const float sf = float(sv);
    if (std::fabs(sv) > (ld)0.005f) a = float(std::pow(O, (ld)sf * (ld)4.0f) * (ld)a);
    if (std::fabs(sf) > 0.005f) {
      const ld k = std::pow(2.0L, (ld)sf * (ld)4.0f);
      vm.pan1 = float((ld)b * (ld)p.f(0x23f8) * k);
      lfo1 = float(k * (ld)lfo1);
    } else vm.pan1 = float((ld)b * (ld)p.f(0x23f8));
    vm.pitch1 = float((ld)a * (ld)b);
  }
  if (p.i(0x217c) > 0) {
    const float b = float((ld)lfo2 + (ld)lfo2 - 1.0L);
    float a = amt(p.f(0x2190));
    const ld sv = sum(11);
    const float sf = float(sv);
    if (std::fabs(sv) > (ld)0.005f) a = float(std::pow(O, (ld)sf * (ld)4.0f) * (ld)a);
    if (std::fabs(sf) > 0.005f) {
      const ld k = std::pow(2.0L, (ld)sf * (ld)4.0f);
      vm.pan2 = float(k * (ld)p.f(0x23fc) * (ld)b);
      lfo2 = float(k * (ld)lfo2);
    } else vm.pan2 = float((ld)b * (ld)p.f(0x23fc));
    vm.pitch2 = float((ld)a * (ld)b);
  }
  // pitch (target 5, semitones: XY * d * 24, bipolar CC (2c - 1) * d * 24) on top of the bend; pan (target 6)
  {
    ld pt = midi.bend(), pn = 0;
    for (int s = 0; s < 4; s++) {
      if (xT(s) == 5) pt += (ld)X * (ld)xD(s) * (ld)24.f;
      if (yT(s) == 5) pt += (ld)Y * (ld)yD(s) * (ld)24.f;
      for (int k = 0; k < 6; k++) if (cT(k, s) == 5) pt += ((ld)CC[k] + (ld)CC[k] - 1.0L) * (ld)cD(k, s) * (ld)24.f;
    }
    for (int s = 0; s < 4; s++) {
      if (xT(s) == 6) pn += (ld)X * (ld)xD(s);
      if (yT(s) == 6) pn += (ld)Y * (ld)yD(s);
      for (int k = 0; k < 6; k++) if (cT(k, s) == 6) pn += ((ld)CC[k] + (ld)CC[k] - 1.0L) * (ld)cD(k, s);
    }
    vm.pitch = float(pt); vm.panMod = float(pn);
  }
  // pulse width / PWM (targets 12..17, float accumulators); [0] / [3] in 2^32 units
  {
    float a[6] = {};
    for (int s = 0; s < 4; s++) {
      auto add = [&](int t, ld v) { if (t >= 12 && t <= 17) a[t - 12] = float(v + (ld)a[t - 12]); };
      add(xT(s), (ld)X * (ld)xD(s));
      add(yT(s), (ld)Y * (ld)yD(s));
      for (int k = 0; k < 6; k++) add(cT(k, s), (ld)cD(k, s) * (ld)CC[k]);
    }
    for (int k = 0; k < 6; k++) vm.pwf[k] = a[k];
    vm.pw[0] = int32_t((int64_t)((ld)a[0] * 4294967296.0L + 0.5L));
    vm.pw[3] = int32_t((int64_t)((ld)a[3] * 4294967296.0L + 0.5L));
  }
  vm.cc = CC; vm.lfo1 = lfo1; vm.lfo2 = lfo2; vm.x = midi.x(); vm.y = midi.y();   /* voices apply their own XY-depth factor to the raw pad */ vm.pedal = midi.pedal(); vm.ctx = ctx_;
  int count = 0; bool any = false;
  auto it = voices_.begin();
  while (it != voices_.end()) {
    if (++count > p.polyphony()) break;
    Voice& v = **it;
    vm.aftertouch = midi.value(p, v.note());
    if (!v.render(p, outL, outR, n, vm)) it = voices_.erase(it);
    else { ++it; any = true; }
  }
  if (count > p.polyphony()) voices_.erase(it, voices_.end());
  return any;
}

}  // namespace oatmeal
