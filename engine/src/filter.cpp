#include "filter.h"
#include <cmath>
#include <cstring>
#include "patch.h"
#include "x87.h"

namespace oatmeal {

using ld = long double;

namespace {

// 10007230: 4097-entry tanh table, T[i] = tanh((i / 2048 - 1) * 8) (_CItanh, double), read with linear interpolation
const float* tanhTable() {
  static float T[4098] = {};
  static bool init = false;
  if (!init) {
    for (int i = 0; i < 0x1001; i++) T[i] = float(std::tanh(double(((ld)i * (ld)0.00048828125f - 1.0L) * (ld)8.f)));
    init = true;
  }
  return T;
}

// soft clip: index = clamp(x, -8, 8) * 256 + 2048 (as (|8+x| - |x-8|) * 128 + 2048), interpolated.
// Types 11/12 take the fraction from the index rounded to float, the phasers from the 80-bit value.
inline ld shape(ld x, bool floatFrac) {
  const float* T = tanhTable();
  const ld v = (std::fabs((ld)8.f + x) - std::fabs(x - (ld)8.f)) * (ld)128.f + (ld)2048.f;
  const int idx = int(v);
  const ld fr = (floatFrac ? (ld)float(v) : v) - (ld)idx;
  return (1.0L - fr) * (ld)T[idx] + fr * (ld)T[idx + 1];
}

}  // namespace

void Filter::reset() {
  fresh_ = true;
  env_.reset();
  std::memset(st_, 0, sizeof st_);
  for (int o : {0x34, 0x40, 0x50, 0x60, 0x74, 0x8c, 0xa4, 0xa8, 0xac, 0xc4, 0xd4, 0xf0}) w(o) = 1.f;
  w(0xc0) = w(0xd0) = 9.99999975e-05f;
}

EnvelopeSettings Filter::envSettings(const Patch& p) const {
  EnvelopeSettings s = EnvelopeSettings::fromProgram(p.data(), 0x205c);
  if (second_) {
    const float k = p.f(0x20f4);
    s.fadeMs = p.f(0x209c);
    s.attackMs *= k; s.holdMs *= k; s.decay1Ms *= k; s.decay2Ms *= k; s.releaseMs *= k;
  }
  return s;
}

int Filter::type(const Patch& p) const {
  const int raw = p.i(0x20dc);
  if (second_) {
    const int hi = raw >> 16;
    if (hi != 0) return hi;
  }
  return raw & 0xffff;
}

void Filter::process(const Patch& p, int sampleRate, float* buf, int n, const FilterInputs& in) {
  const int t = type(p);
  if (t == 0 || n < 1 || !buf) return;
  float sr = float(sampleRate);
  if (!(sr >= 44100.f)) sr = 44100.f;

  // filter envelope (block rate), velocity sensitivity (0x2518)
  EnvelopeSettings es = envSettings(p);
  es.update(sampleRate);
  float env = env_.processBlock(es, n, in.envSpeed, in.pedal);
  const float sens = p.f(0x2518);
  if (sens > 0.00100000005f) env = float(std::pow((ld)in.velocity, (ld)sens + (ld)sens) * (ld)env);
  else if (sens < -0.00100000005f) env = float(((ld)in.velocity * (ld)sens + 1.0L) * (ld)env);

  // cutoff (Hz): c^3 * 10980 + 20, aftertouch, keytrack
  const ld c = p.f(0x20e0);
  float cut = float(c * c * c * (ld)10980.f + (ld)20.f);
  const ld O = p.f(0x2358);
  const float at = p.f(0x20fc);
  if (std::fabs(at) > 9.99999975e-05f)
    cut = float(std::pow(O, (ld)in.aftertouch * (ld)at * (ld)0.0833333358f) * (ld)cut);
  const float kt = p.f(0x20ec);
  if (std::fabs(kt) > 9.99999997e-07f) {
    float m = in.keyMul;
    if (!(m >= 0.0625f)) m = 0.0625f;
    const ld x = (ld)in.keyFreq / (ld)p.f(0x2354) * (ld)m;
    const ld e = std::log2(x) * 0.693147180559945309417L * (ld)kt +
                 (ld)p.f(0x2360) * (ld)p.lnOctave() * (ld)0.0833333358f;
    cut = float(std::exp2(e * 1.44269504088896340736L) * (ld)cut);
  }
  // mod sums (10007614): envmod e (XY / CC target 4), resonance (XY / CC target 3: X / Y depth sums, CC d*cc),
  // cutoff (target 1, filter 2: target 2): X / Y depth sums and CC d*cc. Slot order X, Y, CC1..6 per slot.
  static const float kZero[6] = {};
  const float* CC = in.cc ? in.cc : kZero;
  const unsigned char* pd = p.data();
  auto pf = [&](int off) { float v; std::memcpy(&v, pd + off, 4); return v; };
  auto pi = [&](int off) { int v; std::memcpy(&v, pd + off, 4); return v; };
  ld eSum = p.f(0x20e8), rX = 0, rY = 0, rC = 0;
  for (int s = 0; s < 4; s++) {
    const int xo = 0x23a8 + 4 * s, yo = 0x23cc + 4 * s;
    if (pi(xo + 0x10) == 4) eSum += (ld)in.x * (ld)pf(xo); else if (pi(xo + 0x10) == 3) rX += (ld)pf(xo);
    if (pi(yo + 0x10) == 4) eSum += (ld)in.y * (ld)pf(yo); else if (pi(yo + 0x10) == 3) rY += (ld)pf(yo);
    for (int k = 0; k < 6; k++) {
      const int t = pi(0x2780 + 0x24 * k + 4 * s);
      const ld v = (ld)pf(0x2770 + 0x24 * k + 4 * s) * (ld)CC[k];
      if (t == 4) eSum += v; else if (t == 3) rC += v;
    }
  }
  float envmod = float(eSum);
  if (eSum < -1.0L) envmod = -1.f;
  else if (eSum > 1.0L) envmod = 1.f;
  const float resX = float(rX), resY = float(rY), resC = float(rC);
  ld cX = 0, cY = 0, cC = 0;
  const int tgt = second_ ? 2 : 1;
  for (int s = 0; s < 4; s++) {
    if (pi(0x23b8 + 4 * s) == tgt) cX += (ld)pf(0x23a8 + 4 * s);
    if (pi(0x23dc + 4 * s) == tgt) cY += (ld)pf(0x23cc + 4 * s);
    for (int k = 0; k < 6; k++)
      if (pi(0x2780 + 0x24 * k + 4 * s) == tgt) cC += (ld)pf(0x2770 + 0x24 * k + 4 * s) * (ld)CC[k];
  }
  const float fX = float(cX), fY = float(cY), fC = float(cC);
  const int l1 = second_ ? 0x2164 : 0x2160, l2 = second_ ? 0x2188 : 0x2184;
  ld E = (((((ld)in.lfo2 * (ld)p.f(l2) + (ld)in.lfo1 * (ld)p.f(l1)) + (ld)fX * (ld)in.x) + (ld)fY * (ld)in.y) +
          (ld)fC) * (ld)4.0f;
  if (second_) E += (ld)p.f(0x20f0) + (ld)p.f(0x20f0);
  E += (ld)envmod * (ld)env * (ld)8.f;
  ld cl = std::pow(O, E) * (ld)cut;
  if (std::fabs(in.cutoffMod) > 9.99999975e-05f)
    cl = std::pow(O, (ld)in.cutoffMod * (ld)0.0833333358f) * (ld)float(cl);
  if (cl < 5.0L) cl = 5.0L;
  // resonance (10007a58): r = (lfo2*L2res + lfo1*L1res) * (1-reso) + reso; each further term t adds
  // t > 0 ? (1-reso)*t : t*reso (X sum * X, float(Y sum * Y), CC sum, then the matrix term)
  const float reso = p.f(0x20e4);
  const float rem = float(1.0L - (ld)reso);
  ld acc = ((ld)in.lfo2 * (ld)p.f(0x218c) + (ld)in.lfo1 * (ld)p.f(0x2168)) * (ld)rem + (ld)reso;
  {
    const ld xt = (ld)resX * (ld)in.x;
    const float yt = float((ld)resY * (ld)in.y);
    acc += xt > 0 ? (ld)rem * xt : xt * (ld)reso;
    acc += yt > 0.f ? (ld)rem * (ld)yt : (ld)yt * (ld)reso;
    acc += resC > 0.f ? (ld)rem * (ld)resC : (ld)resC * (ld)reso;
  }
  float R = float((in.resMod > 0.f ? (ld)rem * (ld)in.resMod : (ld)in.resMod * (ld)reso) + acc);
  if (R > 1.f) R = 1.f;
  else if (R < 0.f) R = 0.f;
  // angle, smoothing
  float wv = float((ld)2.f / (ld)sr * (ld)3.14159274f * cl);
  if (t == 11 || t == 12 || t == 2 || t == 3 || t == 8 || t == 9) wv = float((ld)wv * (ld)0.5f);
  {
    const ld lim = (ld)3.14159274f * (ld)0.980000019f;
    if ((ld)wv > lim) wv = float(lim);
  }
  const float sm = float(1.0L - std::pow(10.0L, ((ld)(-n) * (ld)1.5f) / ((ld)sr * (ld)0.0200000014f)));

  switch (t) {
    case 1:
    case 4: {   // 1-pole low / high pass
      const ld co = x87cos((ld)wv), si = x87sin((ld)wv);
      ld g = (si + co - 1.0L) / co * (ld)0.5f;
      const int o = t == 1 ? 0x34 : 0x40;
      float& G = w(o); float& x1 = w(o + 4); float& y1 = w(o + 8);
      if (t == 4) g = 1.0L - g;
      if (fresh_) G = float(g);
      else g = (g - (ld)G) * (ld)sm + (ld)G;
      const float step = float((g - (ld)G) / (ld)n);
      for (int i = 0; i < n; i++) {
        const ld gl = (ld)step + (ld)G;
        G = float(gl);
        const float x = buf[i];
        float y;
        if (t == 1) y = float((1.0L - (gl + gl)) * (ld)y1 + ((ld)x + (ld)x1) * gl);
        else y = float(((gl + gl) - 1.0L) * (ld)y1 + ((ld)x - (ld)x1) * gl);
        buf[i] = y; x1 = x; y1 = y;
      }
      break;
    }
    case 2: {   // 2-pole low pass: state-variable filter, two iterations per sample, output * sqrt(1/q)
      ld f = x87sin((ld)wv * (ld)0.5f); f = f + f;
      if (f > (ld)1.20000005f) f = (ld)1.20000005f;
      ld q = 1.0L - (ld)R * (ld)0.995000005f;
      float qt = float(q);
      const float inv = float(1.0L / (ld)n);
      float& F = w(0x4c); float& Q = w(0x50); float& L = w(0x54); float& B = w(0x58);
      if (fresh_) { F = float(f); Q = float(q); }
      else {
        f = (f - (ld)F) * (ld)sm + (ld)F;
        q = (q - (ld)Q) * (ld)sm + (ld)Q;
        qt = float(q);
      }
      const float df = float((f - (ld)F) * (ld)inv);
      const float dq = float(((ld)qt - (ld)Q) * (ld)inv);
      ld g = std::sqrt(1.0L / (ld)Q);
      const float dg = float((std::sqrt(1.0L / (ld)qt) - g) * (ld)inv);
      for (int i = 0; i < n; i++) {
        const ld Fl = (ld)df + (ld)F; F = float(Fl);
        const ld Ql = (ld)dq + (ld)Q; Q = float(Ql);
        g += (ld)dg;
        const ld x = buf[i];
        const ld Lx = Fl * (ld)B + (ld)L; L = float(Lx);
        const ld Bx = ((Ql * x - Lx) - Ql * (ld)B) * Fl + (ld)B; B = float(Bx);
        const ld Lx2 = Fl * Bx + (ld)L; L = float(Lx2);
        B = float(((Ql * x - Lx2) - Ql * (ld)B) * Fl + (ld)B);
        buf[i] = float(g * (ld)L);
      }
      break;
    }
    case 3:
    case 5:
    case 6:
    case 11:
    case 12: {
      // state-variable filters with smoothed f/q and a per-sample gain ramp:
      //  5: 2P highpass (one pass, out = (h + h') * sqrt(1/q) / 2)
      //  3: 4P lowpass (two LP stages, two passes, out = L2 / q)
      //  6: 4P highpass (two HP stages, one pass, out = (h2 + h2') / 2q)
      // 11: nonlinear 2P lowpass (like 2 with the low-pass state soft-clipped)
      // 12: nonlinear 4P lowpass (like 3 with the second stage's low-pass state soft-clipped)
      const int o = (t == 5) ? 0x5c : (t == 6) ? 0x88 : (t == 11) ? 0x4c : 0x70;
      float& F = w(o); float& Q = w(o + 4);
      ld f = x87sin((ld)wv * (ld)0.5f); f = f + f;
      if (f > (ld)1.20000005f) f = (ld)1.20000005f;
      ld q = 1.0L - (ld)R * (ld)0.995000005f;
      float qt = float(q);
      const float inv = float(1.0L / (ld)n);
      if (fresh_) { F = float(f); Q = float(q); }
      else {
        f = (f - (ld)F) * (ld)sm + (ld)F;
        q = (q - (ld)Q) * (ld)sm + (ld)Q;
        qt = float(q);
      }
      const float df = float((f - (ld)F) * (ld)inv);
      const float dq = float(((ld)qt - (ld)Q) * (ld)inv);
      auto gain = [t](ld qq) -> ld {
        switch (t) {
          case 5: return std::sqrt(1.0L / qq) * (ld)0.5f;
          case 6: return (ld)0.5f / qq;
          case 11: return std::sqrt(1.0L / qq);
          default: return 1.0L / qq;   // 3, 12
        }
      };
      ld g = gain((ld)Q);
      const float dg = float((gain((ld)qt) - g) * (ld)inv);
      for (int i = 0; i < n; i++) {
        const ld Fl = (ld)df + (ld)F; F = float(Fl);
        const ld Ql = (ld)dq + (ld)Q; Q = float(Ql);
        g += (ld)dg;
        const ld x = buf[i];
        if (t == 5) {
          float& L = w(0x64); float& B = w(0x68); float& H = w(0x6c);
          const ld Lx = Fl * (ld)B + (ld)L; L = float(Lx);
          const ld h = ((Ql * x - Lx) - Ql * (ld)B);
          B = float(h * Fl + (ld)B);
          buf[i] = float((h + (ld)H) * g);
          H = float(h);
        } else if (t == 6) {
          float& L1 = w(0x90); float& B1 = w(0x94); float& L2 = w(0x98); float& B2 = w(0x9c); float& H = w(0xa0);
          const ld Lx = Fl * (ld)B1 + (ld)L1; L1 = float(Lx);
          const ld h1 = (Ql * x - Lx) - Ql * (ld)B1;
          B1 = float(h1 * Fl + (ld)B1);
          const ld L2x = Fl * (ld)B2 + (ld)L2; L2 = float(L2x);
          const ld h2 = (h1 * Ql - L2x) - Ql * (ld)B2;
          B2 = float(h2 * Fl + (ld)B2);
          buf[i] = float((h2 + (ld)H) * g);
          H = float(h2);
        } else if (t == 11) {
          float& L = w(0x54); float& B = w(0x58);
          const ld Ls = shape(Fl * (ld)B + (ld)L, true); L = float(Ls);
          const ld Bx = ((Ql * x - Ls) - Ql * (ld)B) * Fl + (ld)B; B = float(Bx);
          const ld Ls2 = shape(Bx * Fl + (ld)L, true); L = float(Ls2);
          B = float(((Ql * x - Ls2) - Ql * (ld)B) * Fl + (ld)B);
          buf[i] = float(g * (ld)L);
        } else {   // 3, 12
          float& L1 = w(0x78); float& B1 = w(0x7c); float& L2 = w(0x80); float& B2 = w(0x84);
          for (int pass = 0; pass < 2; pass++) {
            const ld Lx = Fl * (ld)B1 + (ld)L1; L1 = float(Lx);
            B1 = float(((Ql * x - Lx) - Ql * (ld)B1) * Fl + (ld)B1);
            ld L2x = Fl * (ld)B2 + (ld)L2;
            if (t == 12) L2x = shape(L2x, true);
            L2 = float(L2x);
            B2 = float(((Ql * (ld)L1 - L2x) - Ql * (ld)B2) * Fl + (ld)B2);
          }
          buf[i] = float(g * (ld)L2);
        }
      }
      break;
    }
    case 8: {   // 2P narrow bandpass: SVF, two passes, out = (b + b') * sqrt(0.01 / (f q)) / 2
      float& F = w(0xc0); float& Q = w(0xc4); float& L = w(0xc8); float& B = w(0xcc);
      ld f = x87sin((ld)wv * (ld)0.5f); f = f + f;
      if (f > (ld)1.20000005f) f = (ld)1.20000005f;
      ld q = 1.0L - (ld)R * (ld)0.995000005f;
      const float inv = float(1.0L / (ld)n);
      if (fresh_) { F = float(f); Q = float(q); }
      else {
        f = (f - (ld)F) * (ld)sm + (ld)F;
        q = (q - (ld)Q) * (ld)sm + (ld)Q;
      }
      const float df = float((f - (ld)F) * (ld)inv);
      const float dq = float((q - (ld)Q) * (ld)inv);
      const float g0 = float(std::sqrt((ld)0.00999999978f / ((ld)F * (ld)Q)) * (ld)0.5f);
      const float dg = float((std::sqrt((ld)0.00999999978f / (f * q)) * (ld)0.5f - (ld)g0) * (ld)inv);
      ld g = g0;
      for (int i = 0; i < n; i++) {
        const ld Fl = (ld)df + (ld)F; F = float(Fl);
        const ld Ql = (ld)dq + (ld)Q; Q = float(Ql);
        g += (ld)dg;
        const ld x = buf[i];
        const ld Lx = Fl * (ld)B + (ld)L; L = float(Lx);
        const ld Bx = ((Ql * x - Lx) - Ql * (ld)B) * Fl + (ld)B; B = float(Bx);
        const float b1 = float(Bx);
        const ld Lx2 = Fl * Bx + (ld)L; L = float(Lx2);
        const ld Bx2 = ((Ql * x - Lx2) - Ql * (ld)B) * Fl + (ld)B; B = float(Bx2);
        buf[i] = float((Bx2 + (ld)b1) * g);
      }
      break;
    }
    case 9: {   // 4P bandpass: LP stage into HP stage, two passes, out = (h2 + h2') * 0.005 / (f q)
      float& F = w(0xd0); float& Q = w(0xd4); float& L1 = w(0xd8); float& B1 = w(0xdc);
      float& L2 = w(0xe0); float& B2 = w(0xe4); float& H = w(0xe8);
      ld f = x87sin((ld)wv * (ld)0.5f); f = f + f;
      if (f > (ld)1.20000005f) f = (ld)1.20000005f;
      ld q = 1.0L - (ld)R * (ld)0.995000005f;
      const ld inv = 1.0L / (ld)n;
      if (fresh_) { F = float(f); Q = float(q); }
      else {
        f = (f - (ld)F) * (ld)sm + (ld)F;
        q = (q - (ld)Q) * (ld)sm + (ld)Q;
      }
      const float df = float((f - (ld)F) * inv);
      const float dq = float((q - (ld)Q) * inv);
      const float g0 = float((ld)0.00499999989f / ((ld)F * (ld)Q));
      const float dg = float(((ld)0.00499999989f / (q * f) - (ld)g0) * inv);
      ld g = g0;
      for (int i = 0; i < n; i++) {
        const ld Fl = (ld)df + (ld)F; F = float(Fl);
        const ld Ql = (ld)dq + (ld)Q; Q = float(Ql);
        g += (ld)dg;
        const ld x = buf[i];
        ld h2 = 0;
        for (int pass = 0; pass < 2; pass++) {
          const ld Lx = Fl * (ld)B1 + (ld)L1; L1 = float(Lx);
          B1 = float(((Ql * x - Lx) - Ql * (ld)B1) * Fl + (ld)B1);
          const ld L2x = Fl * (ld)B2 + (ld)L2; L2 = float(L2x);
          h2 = (Ql * (ld)L1 - L2x) - Ql * (ld)B2;
          if (pass == 0) H = float(h2);
          B2 = float(h2 * Fl + (ld)B2);
        }
        buf[i] = float((h2 + (ld)H) * g);
      }
      break;
    }
    case 7: {   // 2P wide bandpass: 1-pole LP (k) into 1-pole HP (m); k, m from the type-1 coefficient and 1 - R
      const ld co = x87cos((ld)wv), si = x87sin((ld)wv);
      float& A = w(0xa4);
      A = float((si + co - 1.0L) / co * (ld)0.5f);
      const float a = float(1.0L - (ld)R);
      float& x1 = w(0xb0); float& y1 = w(0xb4); float& yp = w(0xb8); float& z1 = w(0xbc);
      for (int i = 0; i < n; i++) {
        const ld oneA = 1.0L - (ld)A;
        const float k = float((ld)a * oneA + (ld)A);
        w(0xa8) = k;
        const ld m = oneA + (ld)a * (ld)A;
        w(0xac) = float(m);
        const float x = buf[i];
        y1 = float((1.0L - ((ld)k + (ld)k)) * (ld)y1 + ((ld)x + (ld)x1) * (ld)k);
        x1 = x;
        buf[i] = float(((m + m) - 1.0L) * (ld)z1 + ((ld)y1 - (ld)yp) * m);
        yp = y1;
        z1 = buf[i];
      }
      break;
    }
    case 10: {   // 2P notch: SVF (no smoothing), out = (h + l) / q
      ld f = x87sin((ld)wv * (ld)0.5f); f = f + f;
      float& F = w(0xec); float& Q = w(0xf0); float& L = w(0xf4); float& B = w(0xf8);
      F = float(f);
      if (f > (ld)1.20000005f) F = 1.20000005f;
      const ld q = 1.0L - (ld)R * (ld)0.995000005f;
      Q = float(q);
      const float gq = float(1.0L / q);
      for (int i = 0; i < n; i++) {
        const ld Lx = (ld)B * (ld)F + (ld)L; L = float(Lx);
        const ld h = ((ld)buf[i] * (ld)Q - Lx) - (ld)B * (ld)Q;
        B = float(h * (ld)F + (ld)B);
        buf[i] = float((h + (ld)L) * (ld)gq);
      }
      break;
    }
    case 13:
    case 14:
    case 15: {   // phasers: 4 / 12 / 36 first-order allpasses with soft-clipped feedback (amount = R)
      const int stages = t == 13 ? 4 : t == 14 ? 12 : 36;
      const float K = t == 13 ? 0.5f : t == 14 ? 0.166666672f : 0.055555556f;
      float& FB = w(0xfc); float& A = w(0x100); float& Y = w(0x224);
      const ld tt = (ld)2.f / (ld)wv * (ld)3.14159274f * (ld)K;
      const ld a = (1.0L - tt) / (tt + 1.0L);
      if (fresh_) { A = float(a); FB = R; }
      else {
        A = float((a - (ld)A) * (ld)sm + (ld)A);
        FB = float(((ld)R - (ld)FB) * (ld)sm + (ld)FB);
      }
      // (the ramps run from the smoothed values to the unsmoothed targets)
      const ld inv = 1.0L / (ld)n;
      const float da = float((a - (ld)A) * inv);
      const float dfb = float(((ld)R - (ld)FB) * inv);
      for (int i = 0; i < n; i++) {
        A = float((ld)da + (ld)A);
        const ld fb = (ld)dfb + (ld)FB; FB = float(fb);
        ld u = (ld)buf[i] - shape((ld)Y, false) * fb;
        for (int k = 0; k < stages; k++) {
          float& s1 = w(0x104 + 4 * k); float& s2 = w(0x194 + 4 * k);
          s2 = float((u * (ld)A + (ld)s1) - (ld)s2 * (ld)A);
          s1 = float(u);
          u = s2;
        }
        Y = float(u);
        buf[i] = Y;
      }
      break;
    }
    default:
      break;
  }
  fresh_ = false;
}

}  // namespace oatmeal
