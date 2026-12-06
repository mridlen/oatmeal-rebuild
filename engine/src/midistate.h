// Oatmeal rebuild — plugin-level MIDI controller state (pressure, bend) (processEvents 100504c7.., smoothing 10068440 / 100684c6 / 100687a9).
// MIDI is handled when the host delivers it (start of the host block), not at the event's sample offset:
//   note-on (vel > 0): channel pressure and the key's poly pressure = curve(vel)
//   0xd0 channel pressure: channel = curve(value);  0xa0 poly pressure: poly[key] = curve(value)
//   0xe0 pitch bend: bend = ((msb-64)*128 + lsb) * range(0x2398) / 8192 semitones (100505bb)
// The channel value is smoothed once per 64-sample chunk: s += (raw - s) * k, k = 1 - p^64,
// p = 1 - (1 - 10^(-2/(sr*0.05))); and snapped (s = raw) at the start of a host block when |raw - s| < 0.001.
// Bend is smoothed the same way; at the start of a host block a raw bend under 0.01 semitones becomes 0.
// Channel filter: an event is dropped unless the patch enables its channel (params 270-285, patch 0x2528 + 4*ch).
// 0xb0 controllers: 64 sustain pedal = value >= 63, only with the "Sustain pedal" option (param 286, 0x2568) on
// (otherwise, and whenever the option is off at process time, the pedal is up). 123-127 = all notes off (the
// voice manager's stopAll). Held pedal: the voice amp envelope releases 128x slower (FUN_100050c0 / 10005a00).
#pragma once
#include <cmath>
#include "patch.h"
#include "rand.h"
#include "x87.h"

namespace oatmeal {

class MidiState {
 public:
  void setSampleRate(int sr) {
    using ld = long double;
    const ld q = 1.0L - std::pow(10.0L, (ld)-2.0f / ((ld)sr * (ld)0.05f));
    const float p = float(1.0L - q);
    p_ = p; sr_ = sr;
    k_ = float(1.0L - std::pow((ld)p, 64.0L));
  }
  static bool channelEnabled(const Patch& p, int status) { return p.i(0x2528 + 4 * (status & 0xf)) != 0; }
  static bool allNotesOff(int status, int d1) {
    const int c = d1 & 0xff;
    return (status & 0xf0) == 0xb0 && c >= 0x7b && c <= 0x7f;
  }
  // call only for events that passed channelEnabled
  void midi(const Patch& patch, int status, int d1, int d2) {
    const int s = status & 0xf0;
    if (s == 0xb0 && (d1 & 0x7f) == 0x40) pedal_ = patch.i(0x2568) != 0 && (d2 & 0x7f) >= 0x3f;
    // 0xb0 (10050675): raw[cc] = value * (1/127) for cc > 0 (the mod matrix CC sources pick theirs by number)
    if (s == 0xb0 && (d1 & 0x7f) > 0) ccRaw_[d1 & 0x7f] = float((long double)(d2 & 0x7f) * (long double)(1.0f / 127.0f));
    if (s == 0x90 && (d2 & 0x7f) > 0) { raw_ = poly_[d1 & 0x7f] = patch.pressureCurve(d2); }
    else if (s == 0xd0) raw_ = patch.pressureCurve(d1);
    else if (s == 0xa0) poly_[d1 & 0x7f] = patch.pressureCurve(d2);
    else if (s == 0xe0)
      bendRaw_ = float((long double)(((d2 & 0xff) - 0x40) * 128 + (d1 & 0xff)) * (long double)patch.f(0x2398) *
                       (long double)0.0001220703125f);
  }
  // 100507be: a controller whose number is the X CC (0x23c8) / Y CC (0x23ec) sets param 196 / 197 (X / Y = 2v - 1,
  // v = value / 127). Call with the (mutable) program for every event that passed channelEnabled.
  static void xyControl(Patch& patch, int status, int d1, int d2) {
    if ((status & 0xf0) != 0xb0 || (d1 & 0x7f) == 0) return;
    const float v = float((long double)(d2 & 0x7f) * (long double)(1.0f / 127.0f));
    const float xy = float((long double)v * 2.0L - 1.0L);
    if ((d1 & 0x7f) == patch.i(0x23c8)) patch.setF(0x23a0, xy);
    if ((d1 & 0x7f) == patch.i(0x23ec)) patch.setF(0x23a4, xy);
  }
  void hostBlockStart(const Patch& patch) {
    if (patch.i(0x2568) == 0) pedal_ = false;   // 100680f0
    if (!(std::fabs(bendRaw_) >= 0.01f)) bendRaw_ = 0.f;
    if (std::fabs((long double)bend_ - bendRaw_) < (long double)0.001f) bend_ = bendRaw_;
    if (std::fabs((long double)smooth_ - raw_) < (long double)0.001f) smooth_ = raw_;
    // XY pad (100684ed): snapped to the program's X / Y when within 0.001
    if (std::fabs((long double)x_ - patch.f(0x23a0)) < (long double)0.001f) x_ = patch.f(0x23a0);
    if (std::fabs((long double)y_ - patch.f(0x23a4)) < (long double)0.001f) y_ = patch.f(0x23a4);
  }
  // suspend (10047b80; also the first step of every setProgram, with the outgoing program live): pressure, bend,
  // pedal, controllers and the XY variation are cleared and the smoothed X / Y (+0x229370 / +0x229374) jump to the live
  // program's X / Y, from where they glide to the next program's. At plugin creation they are 0; loading a chunk
  // leaves them alone.
  void suspend(const Patch& live) {
    raw_ = smooth_ = bendRaw_ = bend_ = 0.f;
    pedal_ = false;
    xOut_ = yOut_ = varX_ = varY_ = 0.f;
    for (int i = 0; i < 4; i++) px_[i] = py_[i] = 0.f;
    for (auto& c : ccRaw_) c = 0.f;
    for (auto& c : cc_) c = 0.f;
    x_ = live.f(0x23a0); y_ = live.f(0x23a4);
    spPh_ = 1.f;
  }
  // Per voice chunk of n samples (10068580 / 10068f0e), before the voices render. Smoothing coefficient
  // 1 - p^n (1 - p^64 for full chunks). XY variation (radius 0x23f0, rate 0x23f4 Hz): a Catmull-Rom spline through
  // random points (r = sqrt(rand 2^-15) * radius, angle = rand * pi * 2^-14), a new point (2 rand draws) each time
  // the phase passes 1 (it starts at 1, so the first chunk always draws); phase += rate / sr * n.
  void chunk(const Patch& patch, int n = 64, Rand* rnd = nullptr) {
    using ld = long double;
    const float step = float((ld)patch.f(0x23f4) / (ld)sr_);
    if (spPh_ >= 1.f) {
      spPh_ = float((ld)spPh_ - 1.0L);
      const int r1 = rnd ? rnd->next() : 16384;
      const float a = float(std::sqrt((ld)r1 * (ld)3.05175781e-05f) * (ld)patch.f(0x23f0));
      const int r2 = rnd ? rnd->next() : 16384;
      const ld ang = (ld)r2 * (ld)3.14159274f * (ld)6.10351562e-05f;
      for (int i = 0; i < 3; i++) { px_[i] = px_[i + 1]; py_[i] = py_[i + 1]; }
      px_[3] = float(x87cos(ang) * (ld)a);
      py_[3] = float(x87sin(ang) * (ld)a);
    }
    auto spline = [&](const float* q) {
      const ld t = spPh_, A = (ld)q[3] * (ld)0.5f;
      ld v = (((ld)q[1] * (ld)1.5f - (ld)q[0] * (ld)0.5f) - (ld)q[2] * (ld)1.5f + A) * t;
      v = (v + (((ld)q[0] - (ld)q[1] * (ld)2.5f) + ((ld)q[2] + (ld)q[2]) - A)) * t;
      v = (v + ((ld)q[2] - (ld)q[0]) * (ld)0.5f) * t + (ld)q[1];
      return float(v);
    };
    varX_ = spline(px_); varY_ = spline(py_);
    spPh_ = float((ld)step * (ld)n + (ld)spPh_);
    const float k = n == 64 ? k_ : float(1.0L - std::pow((ld)p_, (ld)(float)n));
    bend_ = float(((ld)bendRaw_ - bend_) * (ld)k + bend_);
    smooth_ = float(((ld)raw_ - smooth_) * (ld)k + smooth_);
    // 100687c9: XY pad and the six matrix CC sources (CC number at 0x276c + 0x24k, 0 = none)
    const ld xl = ((ld)patch.f(0x23a0) - x_) * (ld)k + x_, yl = ((ld)patch.f(0x23a4) - y_) * (ld)k + y_;
    x_ = float(xl); y_ = float(yl);
    xOut_ = float(xl + (ld)varX_); yOut_ = float(yl + (ld)varY_);
    for (int j = 0; j < 6; j++) {
      const int c = patch.i(0x276c + 0x24 * j);
      if (c > 0 && c < 128) cc_[j] = float(((ld)ccRaw_[c] - cc_[j]) * (ld)k + cc_[j]);
    }
  }
  float x() const { return xOut_; }   // XY pad as handed to the voice manager (smoothed + variation)
  float y() const { return yOut_; }
  const float* cc() const { return cc_; }
  float bend() const { return bend_; }
  bool pedal() const { return pedal_; }
  float value(const Patch& p, int note) const {
    const int m = p.aftertouchMode();
    return m == 1 ? smooth_ : m == 2 ? poly_[note & 0x7f] : 1.f;
  }
 private:
  float raw_ = 0.f, smooth_ = 0.f, k_ = 1.f, bendRaw_ = 0.f, bend_ = 0.f;
  float poly_[128] = {};
  float ccRaw_[128] = {}, cc_[6] = {}, x_ = 0.f, y_ = 0.f, xOut_ = 0.f, yOut_ = 0.f;
  float p_ = 0.f, spPh_ = 1.f, varX_ = 0.f, varY_ = 0.f, px_[4] = {}, py_[4] = {};
  int sr_ = 44100;
  bool pedal_ = false;
};

}  // namespace oatmeal
