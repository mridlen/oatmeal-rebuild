// Oatmeal rebuild — setParameter port (see param.h)
#include "param.h"
#include <cmath>
#include <cstring>
#include "param_table.h"

namespace oatmeal {

namespace {
using ld = long double;
void wrF(uint8_t* d, int off, ld x) { const float f = float(x); std::memcpy(d + off, &f, 4); }
void wrI(uint8_t* d, int off, int32_t x) { std::memcpy(d + off, &x, 4); }
float rdF(const uint8_t* d, int off) { float f; std::memcpy(&f, d + off, 4); return f; }
int32_t ftol(ld x) { return int32_t(int64_t(x)); }                 // MSVC _ftol: truncate, low 32 bits
template <class T> T rd(const uint8_t* p) { T v; std::memcpy(&v, p, sizeof v); return v; }
#include "getparam_gen.inc"
}  // namespace

float getParameter(const uint8_t* data, int index) {
  if (index < 0 || index >= kNumParams) return 0.f;
  return float(getParamImpl(data, unsigned(index)));
}

const ParamDef& paramDef(int i) { return ptab::kParams[i]; }

// the value a float parameter stores for normalised v, before rounding to float (also used for the display text,
// which the original computes from the normalised value)
static ld valueOf(const ParamDef& p, ld v) {
  const float vf = float(v);
  const ld a = p.a, b = p.b;
  switch (p.kind) {
    case PK::Raw: return v;
    case PK::Lin: return v * a + b;
    case PK::Bip: return (v * 2 - 1) * a + b;
    case PK::Sq: return v * v * a + b;
    case PK::SqHalf: return v * v * 19990 + 10;
    case PK::Cube: return v * v * v * a + b;
    case PK::Db: return (vf > 0.f || std::isnan(vf)) ? (ld)std::pow(10.0, double((v * 90 - 60) * (ld)0.0500000007f)) : 0;
    case PK::Db3: return vf != 0.f ? (ld)std::pow(10.0, double((v - 1) * 3)) : 0;
    case PK::Ratio30: return vf > 0.5f ? (v - 0.5L) * 30 + 1 : vf < 0.5f ? 1.0L / ((0.5L - v) * 30 + 1) : 1.0L;
    case PK::Speed: return v * 3 < 1.0L ? 1.0L / (4 - v * 9) : (v * 1.5L - 0.5L) * 255 + 1;
    case PK::Snap: {
      ld x = v * 4 - 2;
      const ld eps = (ld)0.00100000005f;
      if (std::fabs(x - 1) < eps) x = 1;
      if (std::fabs(1 + x) < eps) x = -1;
      if (std::fabs(x) < eps) x = 0;
      return x;
    }
    case PK::Ratio8: return vf > 0.5f ? 1.0L / ((v - 0.5L) * 8 + 1) : (0.5L - v) * 8 + 1;
    case PK::Glide120: return vf == 1.f ? 120.0L : v * v * (ld)29.8999996f + (ld)0.100000001f;
    case PK::Step: return vf <= 0.25f ? 1.0L / ((1 - v * 4) * 7 + 1) : (v - 0.25L) * (ld)41.3333321f + 1;
    case PK::Octave: {
      ld x = v * 4 + 1;
      if (x < (ld)1.00999999f) x = (ld)1.00999999f;
      if (std::fabs(2 - x) < (ld)0.00999999978f) x = 2;
      return x;
    }
    case PK::Semis: return (ld)std::floor(double((v * 2 - 1) * 48 + 0.5L)) * (ld)0.0833333358f;
    default: return 0;   // integer kinds
  }
}

void setParameter(uint8_t* d, int index, float vf) {
  if (index < 0 || index >= kNumParams) return;
  const ParamDef& p = ptab::kParams[index];
  const ld v = vf;
  const int o = p.off;
  switch (p.kind) {
    case PK::Raw: std::memcpy(d + o, &vf, 4); break;
    case PK::Int: wrI(d, o, ftol(v * p.a + 0.5L) + int32_t(p.b)); break;
    case PK::Lo16: {
      uint32_t w; std::memcpy(&w, d + o, 4);
      wrI(d, o, int32_t((w & 0xffff0000u) | uint32_t(ftol(v * 15 + 0.5L))));
      break;
    }
    case PK::Hi16: {
      uint32_t w; std::memcpy(&w, d + o, 4);
      wrI(d, o, int32_t((w & 0xffffu) | (uint32_t(ftol(v * 15 + 0.5L)) << 16)));
      break;
    }
    case PK::SqHalf:
      wrF(d, o, valueOf(p, v));
      wrF(d, o + 4, (ld)rdF(d, o) * 0.5L);
      break;
    default: wrF(d, o, valueOf(p, v)); break;
  }
}

}  // namespace oatmeal

// ---- display text (getParameterDisplay 1004f5b0 -> formatter 100405f0) ----
#include "param_labels.h"
#include "param_names.h"
#include <cstdio>
#include <string>

namespace oatmeal {

namespace {
// the original's printf (MSVC 6) rounds the decimal digits half up (glibc: exact halfway binary values to even)
double away(double a) { return a + std::copysign(std::fabs(a) * 1e-13, a); }
std::string fmt(const char* f, double a, double b = 0) { char s[96]; std::snprintf(s, sizeof s, f, away(a), away(b)); return s; }
bool in(int p, std::initializer_list<int> l) { for (int x : l) if (x == p) return true; return false; }
std::string ratio(double r) { return r >= 1 ? fmt("*%.4f", r) : fmt("/%.4f", 1 / r); }
}  // namespace

// parameters whose text the original computes from the normalised value (getParameter) rather than the stored field
static bool displayFromNorm(int p);

int paramStepCount(int p) {
  if (p < 0 || p >= kNumParams || plab::kParamSet[p] < 0) return 0;
  return plab::kSets[plab::kParamSet[p]].count;
}
int paramStep(const uint8_t* d, int p) {
  const int n = paramStepCount(p);
  if (!n) return 0;
  const ParamDef& def = ptab::kParams[p];
  int32_t k; std::memcpy(&k, d + def.off, 4);
  if (def.kind == PK::Lo16) k &= 0xffff;
  if (def.kind == PK::Hi16) k = (k >> 16) & 0xffff;
  k -= plab::kSets[plab::kParamSet[p]].first;
  return k < 0 ? 0 : k >= n ? n - 1 : k;
}
float paramNormForStep(int p, int step) {
  const int n = paramStepCount(p);
  if (!n) return 0;
  const ParamDef& def = ptab::kParams[p];
  const int k = plab::kSets[plab::kParamSet[p]].first + (step < 0 ? 0 : step >= n ? n - 1 : step);
  const double v = (def.kind == PK::Lo16 || def.kind == PK::Hi16) ? k / 15.0 : (k - def.b) / def.a;
  return float(v < 0 ? 0 : v > 1 ? 1 : v);
}

const char* paramName(int p) { return p >= 0 && p < kNumParams ? pnames::kNames[p] : ""; }

std::string paramDisplay(const uint8_t* d, int p, int source) {
  if (p < 0 || p >= kNumParams) return "";
  const ParamDef& def = ptab::kParams[p];
  const int ps = plab::kParamSet[p];
  if (ps >= 0) {
    int32_t k; std::memcpy(&k, d + def.off, 4);
    if (def.kind == PK::Lo16) k &= 0xffff;
    if (def.kind == PK::Hi16) k = (k >> 16) & 0xffff;
    const plab::LabelSet& s = plab::kSets[ps];
    if (k >= s.first && k < s.first + s.count) return s.text[k - s.first];
    return std::to_string(k);
  }
  const float g = getParameter(d, p);
  const bool norm = source ? source == 2 : displayFromNorm(p);
  const double x = norm ? double(valueOf(def, g)) : (double)rdF(d, def.off);
  const double pct = x * 100;
  if (p == 3 || p == 9) { uint32_t u; std::memcpy(&u, d + def.off, 4); return fmt("%.2f %%", u * 100.0 / 4294967296.0); }
  if (in(p, {1, 7, 15, 88, 89, 95, 96, 107})) return x <= 0 ? "-inf dB" : fmt("%.2f dB", 20 * std::log10(x));
  if (in(p, {2, 8, 59})) return fmt("%.2f semitones", x);
  if (in(p, {4, 10, 13})) return fmt("%.3f Hz", x);
  if (p == 17 && x == 0) return "no filtering";
  if (in(p, {86, 87, 93, 94, 102, 108})) return fmt("%.1f %%", pct);
  if (p == 12) return fmt("%.2f st (", x * 12) + ratio(std::pow((double)rdF(d, 0x2358), x)) + ")";
  if (p == 18) return fmt("%.2f st (", x) + ratio(std::pow(2.0, x / 12)) + ")";
  if (p >= 157 && p <= 163) return fmt("%.3f st (", x) + ratio(std::pow(2.0, x / 12)) + ")";
  if (in(p, {14, 16, 113, 174, 175, 176, 223, 224, 225, 226, 227})) return fmt("%.2f dB", x);
  if (p == 21 || p == 32) return x < 1 ? fmt("1/%.3f units", 1 / x) : fmt("%.3f units", x);
  if (in(p, {24, 25, 35, 36})) return fmt("%.4f octaves", x * 4);
  if (p == 57) return fmt("%.3f octaves", x * 8);
  if (p == 27 || p == 38) return fmt("%.3f st", 24 * x * x * x * x);
  if (p == 43) { const double hz = 20 + 10980 * x * x * x; return fmt("%.2f Hz (", hz) + ratio(hz / 440) + ")"; }
  // envelopes: base 0x2018 (amp), 0x205c (filter), 0x2450 / 0x24b0 (mod); +0x0c decay 1, +0x2c breakpoint, +0x30 sustain
  for (int base : {0x2018, 0x205c, 0x2450, 0x24b0}) {
    const int rel = def.off - base;
    if (rel < 0 || rel > 0x34 || p < 45) continue;
    const bool amp = base == 0x2018;
    auto level = [&](double v) {
      return amp ? (v <= 0 ? fmt("-inf dB (%.2f %%)", v * 100) : fmt("%.2f dB (%.2f %%)", 20 * std::log10(v), v * 100))
                 : fmt("%.2f %%", v * 100);
    };
    if (rel == 0x0c && rdF(d, base + 0x2c) >= 1) return "skip (breakpoint is 0 dB)";
    if (rel == 0x2c) return x >= 1 ? "skip decay 1" : level(x);
    if (rel == 0x30 || rel == 0x34) return level(x);
    if (rel <= 0x14) return fmt("%.2f ms", x);
  }
  if (in(p, {71, 72, 105, 166, 168})) return fmt("%.2f ms", x);
  if (in(p, {52, 196, 197, 216})) return fmt("%.4f", x);
  if (p == 55) return fmt("%.2f st", x * 24);
  if (in(p, {194, 165, 167, 169})) return fmt("%.2f st", x);
  if (p == 170) return fmt("%.2f st/sec", x);
  if (p == 56) return g < 0.5f ? fmt("/%.3f", x) : fmt("*%.3f", 1 / x);
  if (p == 70 || p == 217) return fmt("%.4f Hz", x);
  if (p == 74) return fmt("%.2f %% wet", pct);
  if (p == 80 || p == 81) return fmt("%.3f units", x);
  if (p == 82 || p == 83)
    return x == 0 ? fmt("%.1f %% (-60.00+ dB)", pct) : fmt("%.1f %% (%.2f dB)", pct, 20 * std::log10(std::fabs(x)));
  if (p == 84) return x > 0.5 ? fmt("%.1f %% right", (x - 0.5) * 200) : fmt("%.1f %% left", (0.5 - x) * 200);
  if (in(p, {85, 97, 98, 99, 100})) return fmt("%.3f Pi", x / 3.14159265358979);
  if (p == 91) return fmt("%.1f", x);
  if (p == 92) return x >= 120 ? "ETERNITY." : fmt("%.2f sec", x);
  if (p == 101) return fmt("%.1f ms", x);
  if (p == 110) return fmt("%.2f %%/octave", pct);
  if (p == 111) return fmt("%.2f %%/octave", pct * 2);
  if (p == 114 || p == 125) return fmt("%.2f cents", x);
  if (p == 132) return x < 1 ? fmt("1/%.0f units", std::floor(1 / x + 0.5)) : fmt("%.0f units", std::floor(x + 0.5));
  if (p == 178 || (p >= 218 && p <= 222)) return fmt("%.2f Hz", x);
  if (p == 179) {
    const double st = 12 * std::log(2.0) / std::log(x);
    return fmt("%.6f (x2 ", x) + (st > 96 ? std::string("> 96.0000 st)") : fmt("= %.4f st)", st));
  }
  if (p == 180 || p == 181) return fmt("%.2f st (%.2f Hz)", x, rdF(d, 0x2354) * std::pow(2.0, x / 12));
  if (p >= 182 && p <= 193) return fmt("%.2f cents (*%.4f)", x, std::pow(2.0, ((p - 182) + x / 100) / 12));
  if (p == 195) return fmt("%.0f st", x * 12);
  if (p >= 228 && p <= 232) return fmt("%.3f", x);
  return fmt("%.2f %%", pct);   // the remaining ones are -1..1 / 0..1 amounts
}

static bool displayFromNorm(int p) {
  static const short kNorm[] = {21, 32, 43, 91, 132, 228, 229, 230, 231, 232, 45, 49, 51, 56, 60, 64, 66, 71, 72, 125, 166, 168, 180, 181, 194, 218, 219, 220, 221, 222, 238, 242, 244, 254, 258, 260};
  for (short q : kNorm) if (q == p) return true;
  return false;
}

}  // namespace oatmeal
