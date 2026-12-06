// Oatmeal rebuild — the original's real FFT (FUN_100066e0 ctor, FUN_10006890 forward, FUN_10006cc0 inverse,
// FUN_10007130 rescale). It is Laurent de Soras' FFTReal: half-complex spectrum layout
//   f[0..n/2] = real parts of bins 0..n/2, f[n/2+k] = imaginary part of bin k (k = 1..n/2-1);
// the inverse is unnormalised. float storage, x87 intermediates (kept as long double here) — needed for the
// wavetables to come out bit-identical to the original's.
#pragma once
#include <vector>

namespace oatmeal {

class FFTReal {
 public:
  explicit FFTReal(int length);
  int length() const { return n_; }
  void forward(float* f, const float* x);        // x (time) -> f (half-complex)
  void inverse(const float* f, float* x);        // f -> x, not scaled
  void rescale(float* x) const;                  // x *= 1/n
 private:
  const float* cosPtr(int level) const { return trig_.data() + (1 << (level - 1)) - 4; }
  int n_, bits_;
  std::vector<int> br_;
  std::vector<float> trig_, buf_;
  float sqrt2_2_;
};

}  // namespace oatmeal
