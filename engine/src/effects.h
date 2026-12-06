// Oatmeal rebuild — master effects chain, run once per host block on the summed voice output (Render 100694b6):
// global distortion (1002e820, modes 0/3), FX1 chorus (10002a60), FX2 delay (10004560), FX3 reverb (1002ccb0),
// then always the 5-band EQ "output stage" (100061a0), then output gain (+0x1e55d0). Each stage takes and returns the
// "signal present" flag; with no signal after the EQ the block is zeroed.
#pragma once
#include <cstdint>
#include <vector>
#include "patch.h"
#include "rand.h"

namespace oatmeal {

// 5-band EQ (object at plugin +0x229300): bands at program 0x2400 freq, 0x2414 gain dB, 0x2428 slope, 0x243c type
// (0 off, 1 peak, 2 low shelf, 3 high shelf); RBJ biquads, transposed direct form II, float state.
class Eq {
 public:
  void reset();                                   // 10006130
  bool process(const Patch& p, int sr, float* L, float* R, int n, bool signal);
 private:
  float s_[5][4] = {};    // per band: L s1, s2, R s1, s2
  float denorm_ = 1e-15f; // +0x58 (0x26901d7d), sign flipped every processed block; added to L, subtracted from R
  int tail_ = -1;         // +0x5c: samples to keep running after the signal stops
};

// FX1 chorus (object at plugin +0x1e7010, 10002a60). Program: 0x2198 mode (0 off, 1 sine, 2 "x^16" warp, 3 sine
// warped by a sine, 4 random walk), 0x219c stereo (0 mono, 1, 2), 0x21a0 voices, 0x21a4 speed Hz, 0x21a8 delay ms,
// 0x21ac depth ms, 0x21b0 mix, 0x21b4 feedback. 32768-sample ring buffers, linear interpolation, DC-blocked feedback
// through a tanh soft clip (10 * tanh(x / 10)).
class Chorus {
 public:
  // 10002810 (+ 100027e0 with a program: also stores the speed). With a program the random-walk delays and their
  // increments are drawn from rand() (4 draws per voice, 16 voices).
  void reset(const Patch* p, int sr, Rand* rnd, bool storeSpeed = true);   // suspend (10002810) keeps the speed
  bool process(const Patch& p, int sr, float* L, float* R, int n, bool signal, Rand* rnd);
 private:
  float bufL_[0x8001] = {}, bufR_[0x8001] = {};   // +0x8, +0x2000c
  uint32_t wp_ = 0;          // +0x40010 write position
  float speed_ = 0.f;        // +0x40014 speed the random increments were drawn for
  bool silent_ = true;       // +0x40018
  int hold_ = 0;             // +0x4001c samples left before going silent
  uint32_t phase_ = 0;       // +0x40020 LFO phase
  uint32_t d_[2][16] = {}, inc_[2][16] = {};   // +0x40024 / +0x40064 delays (15.17), +0x400a4 / +0x400e4 increments
  float prevL_ = 0, hpL_ = 0, prevR_ = 0, hpR_ = 0;   // +0x40124 / +0x40128 / +0x4012c / +0x40130
};

// FX2 delay (object at plugin +0x227144, 10004560). Program: 0x21b8 on, 0x21bc unit, 0x21c0 quantize, 0x21c4 / 0x21c8
// reverse L / R (0 off, 1 output only, 2 also feedback), 0x21cc input pan, 0x21d0 rotation (rad), 0x21d4 / 0x21dc length
// L / R, 0x21d8 / 0x21e0 feedback L / R, 0x21e4 lowpass, 0x21e8 highpass, 0x21ec dry, 0x21f0 wet.
class Delay {
 public:
  void reset();   // 100044f0 (keeps the buffers' lengths)
  bool process(const Patch& p, int sr, double spq, float* L, float* R, int n, bool signal);
 private:
  std::vector<float> buf_[2];
  int len_[2] = {-1, -1}, rp_[2] = {0, 0};
  float lpIn_[2] = {}, lp_[2] = {}, hpIn_[2] = {}, hp_[2] = {};
  bool silent_ = true; int count_ = 0;
  float angle_ = 0.f;   // +0x48 previous rotation
};

// FX3 reverb (object at plugin +0x227190, 1002ccb0): 8-line FDN. Program: 0x21f4 on, 0x21f8 size (ms), 0x21fc decay
// (s, >= 30 infinite), 0x2200 dullness (lowpass), 0x2204 brightness (highpass), 0x2208 dry, 0x220c wet, 0x2210..0x2218
// matrix angles, 0x221c output rotation, 0x2220 predelay ms (< -0.1: delays the dry signal, > 0.1: the wet), 0x2224 early mix.
class Reverb {
 public:
  void reset();   // 1002ca00
  bool process(const Patch& p, int sr, float* L, float* R, int n, bool signal);
 private:
  float dn_ = 0.f;                       // +0x8 denormal offset (sign flipped per block)
  float lpIn_[8] = {}, lp_[8] = {}, hpIn_[8] = {}, hp_[8] = {};
  float apX_[8] = {}, apY_[8] = {}, apC_[8] = {};
  float er_[2][1024] = {}; int erPos_ = 0;
  std::vector<float> line_[8]; int len_[8] = {}, pos_[8] = {};
  float size_ = 0.f;                     // +0x2158 samples per line unit at the last allocation
  std::vector<float> pd_[2]; int pdLen_ = 0, pdW_ = 0, pdR_ = 0;
  bool silent_ = false; int count_ = 0;
};

// Distortion (1002e820; global object plugin +0x1e6df8, per voice +0x2540 / +0x2758). Program: 0x233c type (0 off,
// 1 hard clip, 2 tanh, 3 sine fold, 4 asymmetric), 0x2340 mode (0 global, 1 / 2 per voice, 3 per voice (no post gain) +
// global), 0x2344 limit dB, 0x2348 pregain, 0x234c postgain, 0x2350 oversampling (0 1x, 1 2x, 2 4x, 3 8x).
// stereo = the global call (flag 1, interleaved L/R, the R branch rounds its FIR sums to float before the clip).
class Distortion {
 public:
  void reset();   // 1002e7d0
  void process(const Patch& p, int sr, float* L, float* R, int n, const float* cc, float X, float Y, bool global);
 private:
  bool first_ = true;
  float pre_ = 0.f, post_ = 0.f;
  float ring_[4][32] = {};   // +0x14 in L, +0x94 in R, +0x114 out L, +0x194 out R (mono: +0x14 in, +0x114 out)
  int idx_ = 0;
};

class Effects {
 public:
  void setSampleRate(int sr) { sr_ = sr; }
  void setSamplesPerQuarter(double spq) { spq_ = spq; }
  void setRand(Rand* r) { rand_ = r; }
  // pre: rand stream for the chorus reset draws (default: the main stream)
  // storeSpeed: 100027e0 (constructor) also stores the chorus speed; the suspend reset (10002810) does not
  void reset(const Patch* p = nullptr, Rand* pre = nullptr, bool storeSpeed = true) { chorus_.reset(p, sr_, pre ? pre : rand_, storeSpeed); delay_.reset(); reverb_.reset(); eq_.reset(); dist_.reset(); }
  // L/R: the block's summed voice output (n samples), replaced by the final output
  // cc / X / Y: the MIDI state's CC values and XY pad (smoothed + variation) for the distortion limit modulation
  void process(const Patch& p, float* L, float* R, int n, bool signal, const float* cc = nullptr, float X = 0.f, float Y = 0.f);
 private:
  int sr_ = 44100;
  Rand* rand_ = nullptr;
  double spq_ = 0.0;
  Chorus chorus_;
  Delay delay_;
  Reverb reverb_;
  Distortion dist_;
  Eq eq_;
};

}  // namespace oatmeal
