// Oatmeal rebuild — one voice (subset of Voice_render_BIG / FUN_10063e20 note-on).
// Implemented: tuning, osc 1 + osc 2 (wave, level, transpose, detune, pulse width, PWM), amp envelope,
// velocity, output gain. Processes in blocks of up to 64 samples (as the original).
#pragma once
#include <cstdint>
#include "effects.h"
#include "envelope.h"
#include "filter.h"
#include "lfo.h"
#include "noise.h"
#include "rand.h"
#include "oscillator.h"
#include "patch.h"

namespace oatmeal {

// Base note frequency (note-on): tune * O^((note - 69)/12). Per-note cents, global transpose and bend are a
// separate float offset C (semitones of O) applied per block as a pitch multiplier O^(C/12).
double noteFrequency(const Patch& p, int note, float offset = 0.f);
float pitchOffset(const Patch& p, int note, float bend = 0.f);

// Per-chunk inputs from the voice manager (RenderVoices_block -> Voice_render_BIG arguments)
struct VoiceMod {
  const float* cc = nullptr;      // CC 1..6 values (0..1), 6 floats
  float lfo1 = 0.f, lfo2 = 0.f;   // global LFO values (used when that LFO is not per note)
  float pitch1 = 0.f, pitch2 = 0.f;   // global LFO pitch terms (semitones before the depth factor)
  float pitch = 0.f;              // bend + XY / CC pitch (semitones), added to the note's tuning offset
  float pan1 = 0.f, pan2 = 0.f, panMod = 0.f;
  int32_t pw[6] = {};             // [0] / [3] pulse width offsets (2^32 units), others float bits (see pwf)
  float pwf[6] = {};              // [1] PWM rate 1, [2] PWM depth 1, [4] rate 2, [5] depth 2
  float aftertouch = 1.f, x = 0.f, y = 0.f;
  bool pedal = false;
  LfoContext ctx;
};

class Voice {
 public:
  Voice();
  void setSampleRate(int sr) { sr_ = sr; env_.setSampleRate(sr); menv_[0].setSampleRate(sr); menv_[1].setSampleRate(sr); }
  // rand() streams: noise generator, and everything else (random amp/pan/phase). The original has one global
  // stream; tests use separate ones to match the harness's OAT_RANDSPLIT mode.
  void setRand(Rand* noise, Rand* main) { rand_ = noise; mainRand_ = main; }
  // Life cycle as the voice manager drives it (see VoiceManager):
  //  create(): a new voice object (FUN_1005d100 ctor + reset without a program + reset with the program)
  //  reset():  FUN_1005d3a0 with the program (a quiet stolen voice)
  //  noteOn(): FUN_10063e20. vel = velocity curve value (may exceed 1 on a re-strike), freq from noteFrequency,
  //            prev = the list head before this note (glide source) or nullptr. A voice that has played a note
  //            since its last reset is "sounding" (+9) and takes the re-strike path.
  void create(const Patch& p);
  void reset(const Patch* p);
  void noteOn(const Patch& p, int note, float vel, double freq, const Voice* prev);
  // 100645a0: age 0, releases the envelopes; the pitch envelope always goes to its release state
  void noteOff(const Patch& p);
  bool held() const { return age_ < 0; }       // +0x2a04 < 0: key down
  int age() const { return age_; }             // samples since note-off
  float envPosition() const { return env_.position(); }
  // Renders up to 64 samples, added to outL/outR. Returns false when the voice has finished.
  // aftertouch: the value the voice manager hands in (1 with aftertouch mode "ignore", else the smoothed channel
  // pressure or the key's poly pressure, see MidiState)
  // pedal: sustain pedal down (amp envelope releases 128x slower)
  bool render(const Patch& p, float* outL, float* outR, int n, const VoiceMod& mod);
  static constexpr int kUnison = 16;
  int note() const { return note_; }
 private:
  int sr_ = 44100, note_ = -1;
  int age_ = -1;            // +0x2a04
  bool sounding_ = false;   // +0x9
  uint32_t osc2Increment(const Patch& p, uint32_t base1, float p2 = 0.f) const;
  float offset_ = 0.f;
  // frequency ramp +0x10 from, +0x14 to, +0x18 position (>= 1: done), +0x1c step per sample (follows glides;
  // used by key pan)
  float frFrom_ = 0.f, frTo_ = 0.f, frPos_ = 2.f, frStep_ = 0.f;
  float penv_ = 0.f;   // +0x2a34 pitch envelope ratio
  int penvState_ = 0;  // +0x2a38: 0 off, 1 return to start (2 ms), 2 attack, 5/6 decay down/up, 7 sustain, 8 release
  float envSpeed_ = 1.f;   // +0x2a24 envelope key tracking
  float mix_ = 0.f;        // +0x2a28 filter mix ramp (F double 1/2)
  float cpL_[128], cpR_[128];   // filter input copies (stack +0x298 / +0x498)
  float pitchEnvFactor(const Patch& p, int n, float speed);
  // modulation (phase 4): voice LFOs +0x29d0 / +0x29e8, mod envelopes +0x2990 / +0x29b0, their scaled values from
  // the previous chunk (+0x2a2c / +0x2a30) and the previous LFO 2 value (+0x2a00)
  Lfo lfo_[2];
  Envelope menv_[2];
  float mval_[2] = {0.f, 0.f}, prevLfo2_ = 0.f;
  Oscillator osc_[2][kUnison];             // [osc][unison copy]: voice +0x60 / +0xde0, stride 0xd8
  float rnd1_[kUnison] = {}, rnd2_[kUnison] = {};   // +0x1b60 detune / +0x1ba0 pan randomness (voice reset)
  float fac_[kUnison], uniGL_[kUnison], uniGR_[kUnison];   // +0x1be0 pitch factors, +0x1c20/+0x1c60 pan gains
  bool stereo_ = false;                    // +0x8: set once the stereo unison path has run (sticky until reset)
  float pan_ = 0.5f, panL_ = 1.f, panR_ = 1.f;   // +0x2a18 position, +0x2a1c/+0x2a20 gains
  void unisonFactors(const Patch& p, int N, float detune);
  Noise noise_;
  Rand* rand_ = nullptr, *mainRand_ = nullptr;
  float velocity_r_ = 1.f, randAmp_ = 1.f, vgTarget_ = 1.f, vgCur_ = 1.f;   // +0x2a08 +0x2a0c +0x2a10 +0x2a14
  Envelope env_;
  EnvelopeSettings envS_;
  // filters: +0x1ca0 filter 1 (L / mono), +0x1ec8 filter 2, +0x20f0 filter 1 R, +0x2318 filter 2 R
  Filter filt_[4] = {Filter(false), Filter(true), Filter(false), Filter(true)};
  Distortion dist_[2];   // +0x2540 / +0x2758 (constructed with the voice, never reset)
  float buf_[128], bufR_[128], envBuf_[128], noiseBuf_[128], uniBuf_[kUnison][128];   // chunks up to 96 samples
};

}  // namespace oatmeal
