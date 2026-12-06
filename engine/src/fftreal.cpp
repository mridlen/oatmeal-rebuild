#include "fftreal.h"
#include <cmath>
#include <utility>

namespace oatmeal {

using ld = long double;

FFTReal::FFTReal(int length) : n_(length) {
  bits_ = 0;
  while ((1 << bits_) < length) bits_++;
  // bit-reverse table (Gray-code style walk, as the ctor)
  br_.assign(n_, 0);
  unsigned rev = 0;
  for (int i = 1; i < n_; i++) {
    unsigned bit = unsigned(n_) >> 1;
    rev ^= bit;
    while (!(rev & bit)) { bit >>= 1; rev ^= bit; }
    br_[i] = int(rev);
  }
  // cos table (FUN_10007170): pi = atan2(1,1)*4; level l = 3..bits-1: 2^(l-1) entries cos(i*pi/2^l)
  if (bits_ > 3) {
    trig_.assign((1 << (bits_ - 1)) - 4, 0.f);
    const ld pi = std::atan2(1.0L, 1.0L) * 4.0L;
    for (int l = 3; l < bits_; l++) {
      const int cnt = 1 << (l - 1);
      const ld mul = pi / (ld)(cnt * 2);
      float* p = trig_.data() + cnt - 4;
      for (int i = 0; i < cnt; i++) p[i] = float(std::cos((ld)i * mul));
    }
  }
  sqrt2_2_ = float(std::sqrt(2.0L) * 0.5L);
  if (bits_ > 2) buf_.assign(n_, 0.f);
}

void FFTReal::rescale(float* x) const {
  const ld mul = 1.0L / (ld)(float)n_;
  for (int i = 0; i < n_; i++) x[i] = float(mul * (ld)x[i]);
}

void FFTReal::forward(float* f, const float* x) {
  if (bits_ <= 2) {
    if (bits_ == 2) {
      f[1] = float((ld)x[0] - x[2]);
      f[3] = float((ld)x[1] - x[3]);
      const ld b0 = (ld)x[0] + x[2], b2 = (ld)x[1] + x[3];
      f[0] = float(b0 + b2);
      f[2] = float(b0 - b2);
    } else if (bits_ == 1) {
      f[0] = float((ld)x[0] + x[1]);
      f[1] = float((ld)x[0] - x[1]);
    } else {
      f[0] = x[0];
    }
    return;
  }
  float *sf, *df;
  if (bits_ & 1) { df = buf_.data(); sf = f; } else { df = f; sf = buf_.data(); }
  // passes 1 and 2
  for (int i = 0; i < n_; i += 4) {
    const int r0 = br_[i], r1 = br_[i + 1], r2 = br_[i + 2], r3 = br_[i + 3];
    float* d = df + i;
    d[1] = float((ld)x[r0] - x[r1]);
    d[3] = float((ld)x[r2] - x[r3]);
    const ld s0 = (ld)x[r0] + x[r1], s2 = (ld)x[r2] + x[r3];
    d[0] = float(s0 + s2);
    d[2] = float(s0 - s2);
  }
  // pass 3
  {
    const ld r = sqrt2_2_;
    for (int i = 0; i < n_; i += 8) {
      sf[i] = float((ld)df[i] + df[i + 4]);
      sf[i + 4] = float((ld)df[i] - df[i + 4]);
      sf[i + 2] = df[i + 2];
      sf[i + 6] = df[i + 6];
      ld v = ((ld)df[i + 5] - df[i + 7]) * r;
      sf[i + 1] = float((ld)df[i + 1] + v);
      sf[i + 3] = float((ld)df[i + 1] - v);
      v = ((ld)df[i + 5] + df[i + 7]) * r;
      sf[i + 5] = float(v + df[i + 3]);
      sf[i + 7] = float(v - df[i + 3]);
    }
  }
  // remaining passes
  for (int pass = 3; pass < bits_; pass++) {
    const int nc = 1 << pass, h = nc >> 1, dn = nc << 1;
    const float* cp = cosPtr(pass);
    for (int ci = 0; ci < n_; ci += dn) {
      const float* sf1r = sf + ci;
      const float* sf2r = sf1r + nc;
      float* dfr = df + ci;
      float* dfi = dfr + nc;
      dfr[0] = float((ld)sf1r[0] + sf2r[0]);
      dfi[0] = float((ld)sf1r[0] - sf2r[0]);
      dfr[h] = sf1r[h];
      dfi[h] = sf2r[h];
      const float* sf1i = sf1r + h;
      const float* sf2i = sf1i + nc;
      for (int i = 1; i < h; i++) {
        const ld c = cp[i], s = cp[h - i];
        ld v = (ld)sf2r[i] * c - (ld)sf2i[i] * s;
        dfr[i] = float((ld)sf1r[i] + v);
        dfr[nc - i] = float((ld)sf1r[i] - v);
        v = (ld)sf2r[i] * s + (ld)sf2i[i] * c;
        dfi[i] = float(v + sf1i[i]);
        dfi[nc - i] = float(v - sf1i[i]);
      }
    }
    std::swap(df, sf);
  }
}

void FFTReal::inverse(const float* f, float* x) {
  if (bits_ <= 2) {
    if (bits_ == 2) {
      const ld b0 = (ld)f[0] + f[2], b2 = (ld)f[0] - f[2];
      const ld b1 = (ld)f[1] + f[1], b3 = (ld)f[3] + f[3];
      x[0] = float(b0 + b1);
      x[2] = float(b0 - b1);
      x[1] = float(b2 + b3);
      x[3] = float(b2 - b3);
    } else if (bits_ == 1) {
      x[0] = float((ld)f[0] + f[1]);
      x[1] = float((ld)f[0] - f[1]);
    } else {
      x[0] = f[0];
    }
    return;
  }
  const float* sf = f;
  float *df, *dfTemp;
  if (bits_ & 1) { df = buf_.data(); dfTemp = x; } else { df = x; dfTemp = buf_.data(); }
  for (int pass = bits_ - 1; pass >= 3; pass--) {
    const int nc = 1 << pass, h = nc >> 1, dn = nc << 1;
    const float* cp = cosPtr(pass);
    for (int ci = 0; ci < n_; ci += dn) {
      const float* sfr = sf + ci;
      const float* sfi = sfr + nc;
      float* df1r = df + ci;
      float* df2r = df1r + nc;
      df1r[0] = float((ld)sfr[0] + sfi[0]);
      df2r[0] = float((ld)sfr[0] - sfi[0]);
      df1r[h] = float((ld)sfr[h] + sfr[h]);
      df2r[h] = float((ld)sfi[h] + sfi[h]);
      float* df1i = df1r + h;
      float* df2i = df1i + nc;
      for (int i = 1; i < h; i++) {
        df1r[i] = float((ld)sfr[i] + sfi[-i]);
        df1i[i] = float((ld)sfi[i] - sfi[nc - i]);
        const ld c = cp[i], s = cp[h - i];
        const ld vr = (ld)sfr[i] - sfi[-i];
        const ld vi = (ld)sfi[i] + sfi[nc - i];
        df2r[i] = float(vr * c + vi * s);
        df2i[i] = float(vi * c - vr * s);
      }
    }
    if (pass < bits_ - 1) { float* t = df; df = const_cast<float*>(sf); sf = t; }
    else { sf = df; df = dfTemp; }
  }
  // antepenultimate pass
  {
    const ld r = sqrt2_2_;
    for (int i = 0; i < n_; i += 8) {
      df[i] = float((ld)sf[i] + sf[i + 4]);
      df[i + 4] = float((ld)sf[i] - sf[i + 4]);
      df[i + 2] = float((ld)sf[i + 2] + sf[i + 2]);
      df[i + 6] = float((ld)sf[i + 6] + sf[i + 6]);
      df[i + 1] = float((ld)sf[i + 1] + sf[i + 3]);
      df[i + 3] = float((ld)sf[i + 5] - sf[i + 7]);
      const ld vr = (ld)sf[i + 1] - sf[i + 3];
      const ld vi = (ld)sf[i + 5] + sf[i + 7];
      df[i + 5] = float((vr + vi) * r);
      df[i + 7] = float((vi - vr) * r);
    }
  }
  // penultimate and last pass
  {
    const float* s2 = df;
    for (int i = 0; i < n_; i += 8, s2 += 8) {
      for (int j = 0; j < 8; j += 4) {
        const ld b0 = (ld)s2[j] + s2[j + 2], b2 = (ld)s2[j] - s2[j + 2];
        const ld b1 = (ld)s2[j + 1] + s2[j + 1], b3 = (ld)s2[j + 3] + s2[j + 3];
        x[br_[i + j]] = float(b0 + b1);
        x[br_[i + j + 1]] = float(b0 - b1);
        x[br_[i + j + 2]] = float(b2 + b3);
        x[br_[i + j + 3]] = float(b2 - b3);
      }
    }
  }
}

}  // namespace oatmeal
