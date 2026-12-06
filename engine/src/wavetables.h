// Oatmeal rebuild — oscillator wavetables.
// Reproduces the original's table generation (FUN_1000f9e0 / FUN_1000fcd0 in Oatmeal.dll):
//   * sine: one 32768-entry cycle
//   * "saw": sqrt-curved ramp  sqrt(i/32768)*1.5 - 1  (zero DC)
//   * triangle: integral of (saw - saw shifted half a cycle), DC removed, peak-normalised
// Saw and triangle each get a "mip set": decimated cycles of 32768..1024 samples (not band-limited),
// plus 128 progressively low-passed 512-sample tables and 128 low-passed 256-sample tables.
#pragma once
#include <cstdint>
#include <vector>

namespace oatmeal {

// Layout matches the original byte-for-byte (offsets in floats), each table followed by a guard sample.
struct MipSet {
  static constexpr int kSize = 0x27d06;
  std::vector<float> data = std::vector<float>(kSize, 0.f);
  void build(const float* cycle32768);       // FUN_1000fcd0
  void buildUser(const float* wave512);      // FUN_1000fc20
};

struct TableView {     // what the oscillator reads for one block
  const float* table;  // first sample
  int shift;           // phase >> shift = index
  uint32_t fracMask;   // phase & mask = fractional part
  float fracScale;     // 2^-shift
};

class Wavetables {
 public:
  static const Wavetables& get();       // built once, shared
  const float* sine() const { return sine_.data(); }   // 32768 + guard, read with shift 17
  const MipSet& saw() const { return saw_; }
  const MipSet& triangle() const { return tri_; }
  static TableView select(const MipSet& set, uint32_t phaseInc);   // FUN_10010060
 private:
  Wavetables();
  std::vector<float> sine_;
  MipSet saw_, tri_;
};

}  // namespace oatmeal
