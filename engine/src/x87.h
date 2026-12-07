// Oatmeal rebuild — x87 instructions the original uses directly (fsin/fcos on 80-bit values).
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#include <type_traits>

namespace oatmeal {

#if defined(__GNUC__) && (defined(__x86_64__) || defined(__i386__)) && !defined(OAT_NO_X87)
inline long double x87sin(long double x) { long double r; __asm__("fsin" : "=t"(r) : "0"(x)); return r; }
inline long double x87cos(long double x) { long double r; __asm__("fcos" : "=t"(r) : "0"(x)); return r; }
// fldln2; fld x; fyl2x -> ln2 * log2(x)
inline long double x87ln(long double x) {
  long double r; __asm__("fldln2\n\tfxch\n\tfyl2x" : "=t"(r) : "0"(x)); return r;
}
#else
inline long double x87ln(long double x) { return logl(x); }
inline long double x87sin(long double x) { return sinl(x); }
inline long double x87cos(long double x) { return cosl(x); }
#endif

// The DSP relies on x87 extended precision (64-bit mantissa) for long double, as the original ran. Linux starts every
// thread like that; a Windows host thread may use 53-bit precision (MSVC's default), which would change the results.
// Every plugin entry point that runs synth code holds one of these: precision control = extended, restored on exit.
struct X87Extended {
#if defined(__GNUC__) && (defined(__x86_64__) || defined(__i386__)) && !defined(OAT_NO_X87)
  unsigned short saved;
  X87Extended() {
    __asm__ volatile("fnstcw %0" : "=m"(saved));
    const unsigned short cw = saved | 0x0300;
    if (cw != saved) __asm__ volatile("fldcw %0" : : "m"(cw));
  }
  ~X87Extended() { __asm__ volatile("fldcw %0" : : "m"(saved)); }
#else
  X87Extended() {}   // no x87 (arm64): nothing to do (user-provided, so a guard object is not an "unused variable")
#endif
  X87Extended(const X87Extended&) = delete;
  X87Extended& operator=(const X87Extended&) = delete;
};

// pow on 80-bit operands, memoised per thread. glibc's powl is far slower than the original's x87 sequence, and the
// engine calls it per voice per block with operands that rarely change (coefficients, ratios): same result, cached.
// Both operands must already be long double, so no float / double call can be widened by accident.
template <class A, class B>
inline long double powc(A x, B y) {
  static_assert(std::is_same<A, long double>::value && std::is_same<B, long double>::value, "powc: long double only");
  constexpr size_t K = sizeof(long double) >= 10 ? 10 : sizeof(long double);   // value bytes (x87: 10, no padding)
  struct Slot { unsigned char k[2 * K]; long double r; bool used; };
  thread_local Slot memo[512];
  unsigned char key[2 * K];
  std::memcpy(key, &x, K); std::memcpy(key + K, &y, K);
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < 2 * K; i++) h = (h ^ key[i]) * 16777619u;
  Slot& s = memo[(h ^ (h >> 15)) & 511];
  if (s.used && std::memcmp(s.k, key, sizeof key) == 0) return s.r;
  s.r = std::pow(x, y);
  std::memcpy(s.k, key, sizeof key); s.used = true;
  return s.r;
}

}  // namespace oatmeal
