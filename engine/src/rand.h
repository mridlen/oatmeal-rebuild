// Oatmeal rebuild — MSVC-compatible rand(): state = state*214013 + 2531011, returns (state >> 16) & 0x7fff.
// The original uses the process-global msvcrt rand(); the engine passes a Rand& to every consumer so the call order
// can be reproduced (tests reset it to the seed the harness uses: OAT_RAND / OAT_RANDSPLIT).
#pragma once
#include <cstdint>

namespace oatmeal {

class Rand {
 public:
  explicit Rand(uint32_t seed = 1) : s_(seed) {}
  void seed(uint32_t s) { s_ = s; }
  int next() { s_ = s_ * 214013u + 2531011u; return int((s_ >> 16) & 0x7fff); }
  uint32_t state() const { return s_; }
  void skip(int n) { while (n-- > 0) next(); }
 private:
  uint32_t s_;
};

}  // namespace oatmeal
