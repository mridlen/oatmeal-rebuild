// Oatmeal rebuild — the 342 automatable parameters (phase 8). Ports Oatmeal_setParameter (10048260): a normalised
// value 0..1 becomes the stored program field(s), with the original's x87 arithmetic. The per-parameter kind, offset
// and constants are generated from the original's code (tools/gen_setparam.py -> param_table.h).
// Derived fields the original also writes into its live copy (envelope rates, pitch envelope ratios, ln octave) are
// not written: the engine computes them from the raw fields.
#pragma once
#include <cstdint>
#include <string>

namespace oatmeal {

enum class PK : uint8_t {
  Raw,       // v
  Lin,       // v*a + b
  Bip,       // (2v - 1)*a + b
  Sq,        // v*v*a + b
  Cube,      // v*v*v*a + b
  Int,       // ftol(v*a + 0.5) + b                     (int field)
  Db,        // v > 0 ? 10^((90v - 60)/20) : 0          (amp, -inf..+30 dB)
  Db3,       // v != 0 ? 10^(3(v - 1)) : 0              (envelope levels)
  Ratio30,   // v > .5: (v-.5)*30+1, v < .5: 1/((.5-v)*30+1), else 1
  SqHalf,    // A = v*v*19990+10 at off, A/2 at off+4  (envelope decay + its half)
  Speed,     // LFO speed: 3v < 1 ? 1/(4-9v) : (1.5v-.5)*255+1
  Lo16, Hi16,// packed shorts at off: ftol(15v + .5) into the low / high half
  Snap,      // 4v-2 snapped to 1 / -1 / 0 within 0.001
  Ratio8,    // v > .5 ? 1/((v-.5)*8+1) : (.5-v)*8+1
  Glide120,  // v == 1 ? 120 : v*v*29.9+.1
  Step,      // v <= .25 ? 1/((1-4v)*7+1) : (v-.25)*41.333+1
  Octave,    // 4v+1, at least 1.01, snapped to 2 within 0.01
  Semis,     // floor((2v-1)*48+.5)/12
};
struct ParamDef { PK kind; uint16_t off; float a, b; };

constexpr int kNumParams = 342;
const ParamDef& paramDef(int index);
// setParameter(index, v) on a v38 program data block (0x2860 bytes); index out of range: nothing
void setParameter(uint8_t* data, int index, float v);
// getParameter (FUN_1004c890, generated from the decompilation -> getparam_gen.inc): stored field(s) -> 0..1
float getParameter(const uint8_t* data, int index);
// display text as the original shows it (getParameterDisplay; the VST 2 host side truncates it to 23 characters)
// (source: 0 = as the original, 1 = from the stored field, 2 = from the normalised value; for tests)
const char* paramName(int index);
// discrete parameters (switches in the GUI): number of states (0 = continuous), current state, normalised value of a state
int paramStepCount(int index);
int paramStep(const uint8_t* data, int index);
float paramNormForStep(int index, int step);
std::string paramDisplay(const uint8_t* data, int index, int source = 0);

}  // namespace oatmeal
