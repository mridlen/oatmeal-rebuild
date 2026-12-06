#include <cstring>
#include "wavetables.h"
#include <cmath>
#include "fftreal.h"

namespace oatmeal {
namespace {

void put(std::vector<float>& d, int off, const float* src, int n) {
  for (int i = 0; i < n; i++) d[off + i] = src[i];
  d[off + n] = src[0];   // guard sample for interpolation
}

}  // namespace

void MipSet::build(const float* cycle) {
  // Decimated levels: 32768 .. 1024 (every other sample, no filtering — as in the original)
  static const int offs[] = {0x1fd05, 0x1bd04, 0x19d03, 0x18d02, 0x18501, 0x18100};
  std::vector<float> lv(cycle, cycle + 32768);
  for (int o : offs) {
    put(data, o, lv.data(), int(lv.size()));
    std::vector<float> half(lv.size() / 2);
    for (size_t i = 0; i < half.size(); i++) half[i] = lv[2 * i];
    lv.swap(half);
  }
  // 512-sample tables (1000fdd0..): spectrum of the 512 cycle (scaled 1/512); table k = inverse FFT after
  // zeroing bins 256..257-k cumulatively (keeps bins 0..256-k)
  put(data, 0x8080, lv.data(), 512);
  static FFTReal fft512(512), fft256(256);
  std::vector<float> F(512), G(512);
  fft512.forward(F.data(), lv.data());
  fft512.rescale(F.data());
  for (int k = 1; k < 128; k++) {
    const int bin = 257 - k;
    F[bin] = 0.f; if (bin < 256) F[256 + bin] = 0.f;
    fft512.inverse(F.data(), &data[0x8080 + k * 0x201]);
    data[0x8080 + k * 0x201 + 512] = data[0x8080 + k * 0x201];
  }
  // 256-sample base: bins 0..128 of the 512 cycle, every other sample; then the same per-harmonic tables
  F[129] = 0.f; F[256 + 129] = 0.f;
  fft512.inverse(F.data(), G.data());
  for (int i = 0; i < 256; i++) data[i] = G[2 * i];
  data[256] = data[0];
  fft256.forward(F.data(), &data[0]);
  fft256.rescale(F.data());
  for (int k = 1; k < 128; k++) {
    const int bin = 129 - k;
    F[bin] = 0.f; if (bin < 128) F[128 + bin] = 0.f;
    fft256.inverse(F.data(), &data[k * 0x101]);
    data[k * 0x101 + 256] = data[k * 0x101];
  }
}

// FUN_1000fc20: user waveform (512 samples) -> spectrum (scaled 1/512) -> zero-padded 32768-point inverse -> mips
void MipSet::buildUser(const float* wave512) {
  static FFTReal fft512(512), fft32k(32768);
  std::vector<float> F(32768, 0.f), out(32768);
  std::vector<float> f(512);
  fft512.forward(f.data(), wave512);
  for (int i = 0; i < 512; i++) f[i] = float((long double)f[i] * (long double)0.001953125f);
  for (int i = 0; i <= 256; i++) F[i] = f[i];              // real parts of bins 0..256
  for (int i = 1; i < 256; i++) F[16384 + i] = f[256 + i]; // imaginary parts of bins 1..255
  fft32k.inverse(F.data(), out.data());
  build(out.data());
}

Wavetables::Wavetables() : sine_(32769) {
  const float pi = 3.14159265358979f;   // single-precision pi, as the original
  std::vector<float> saw(32768), tri(32768);
  for (int i = 0; i < 32768; i++) {
    sine_[i] = float(std::sin(double(pi) * i * (1.0 / 16384)));
    saw[i] = float(std::sqrt(i * (1.0 / 32768)) * 1.5 - 1.0);
  }
  sine_[32768] = 0.f;
  // triangle (1000fa5e): running sum of saw(i) - saw(i - 1/2 cycle), kept in an x87 register (extended);
  // mean and peak stored as float, scaled by the extended 1/peak
  using ld = long double;
  ld acc = 0, sum = 0;
  for (int i = 0; i < 32768; i++) {
    acc += (ld)saw[i] - (ld)saw[(i - 0x4000) & 0x7fff];
    sum += acc;
    tri[i] = float(acc);
  }
  const float mean = float(sum * (ld)3.0517578125e-05f);
  float peak = 9.99999996e-13f;
  ld peakX = peak;
  for (int i = 0; i < 32768; i++) {
    const ld v = (ld)tri[i] - mean;
    tri[i] = float(v);
    const ld a = std::fabs(v);
    const float af = float(a);
    if (a > peakX) peakX = af;
  }
  peak = float(peakX);
  const ld inv = 1.0L / (ld)peak;
  for (int i = 0; i < 32768; i++) tri[i] = float(inv * (ld)tri[i]);
  saw_.build(saw.data());
  tri_.build(tri.data());
}

const Wavetables& Wavetables::get() {
  static const Wavetables w;
  return w;
}

TableView Wavetables::select(const MipSet& set, uint32_t inc) {
  struct Lv { uint32_t lim; int shift; int off; };
  static const Lv lv[] = {{0x20000, 17, 0x1fd05}, {0x40000, 18, 0x1bd04}, {0x80000, 19, 0x19d03},
                          {0x100000, 20, 0x18d02}, {0x200000, 21, 0x18501}, {0x400000, 22, 0x18100},
                          {0x800000, 23, 0x8080}};
  auto view = [&](int off, int shift) {
    return TableView{set.data.data() + off, shift, (1u << shift) - 1, std::ldexp(1.f, -shift)};
  };
  for (const auto& l : lv) if (inc < l.lim) return view(l.off, l.shift);
  if (inc < 0x1000000) {
    // 10010217: x87, one _ftol of the extended result (float arithmetic picks the neighbouring table at boundaries)
    int k = int((long double)257.f - (long double)256.f / ((long double)inc * (long double)(1.f / 8388608.f)));
    if (k > 127) return view(0, 24);
    if (k < 0) k = 0;
    return view(0x8080 + k * 0x201, 23);
  }
  if (inc < 0x2000000) return view(0, 24);
  int k = int((long double)129.f - (long double)128.f / ((long double)inc * (long double)(1.f / 16777216.f)));
  if (k > 127) k = 127;
  if (k < 0) k = 0;
  return view(k * 0x101, 24);
}

}  // namespace oatmeal
