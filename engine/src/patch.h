// Oatmeal rebuild — program ("patch") data. Fields are read straight from the original program layout
// (offsets relative to the start of program data, i.e. after the 16-byte "Oatmeal.prgm" tag). See PARAMS.md.
#pragma once
#include "x87.h"
#include <cstdint>
#include <cstring>
#include <vector>
#include <memory>
#include "envelope.h"
#include "wavetables.h"

namespace oatmeal {

class Patch {
 public:
  static constexpr int kDataSize = 0x2860;          // v38 data block
  Patch() : d_(kDataSize, 0) {}
  // a v38 data block (older versions are converted by preset.h: loadProgramChunk / loadBankChunk); rebuilds the user
  // wavetables
  bool load(const unsigned char* programData, size_t n);
  const float* userWave(int k) const { return reinterpret_cast<const float*>(&d_[0x10 + 0x800 * k]); }   // 512 floats
  const MipSet& userTable(int k) const { return *user_[k]; }   // FUN_1000fc20 of userWave(k)
  void rebuildUserTables();
  float f(int off) const { float v; std::memcpy(&v, &d_[off], 4); return v; }
  int32_t i(int off) const { int32_t v; std::memcpy(&v, &d_[off], 4); return v; }
  uint32_t u(int off) const { uint32_t v; std::memcpy(&v, &d_[off], 4); return v; }
  const unsigned char* data() const { return d_.data(); }
  unsigned char* mutableData() { return d_.data(); }   // parameter edits (setParameter)
  void setF(int off, float v) { std::memcpy(&d_[off], &v, 4); }

  // --- named fields used by the engine so far ---
  int wave(int osc) const { return i(osc ? 0x2108 : 0x2104); }
  float afterpitch(int osc) const { return f(osc ? 0x2110 : 0x210c); }
  uint32_t pulseWidth(int osc) const { return u(osc ? 0x2118 : 0x2114); }
  float pwmDepth(int osc) const { return f(osc ? 0x2120 : 0x211c); }
  float pwmRate(int osc) const { return f(osc ? 0x2128 : 0x2124); }   // Hz
  float oscAmp(int osc) const { return f(osc ? 0x2130 : 0x212c); }    // linear
  float osc2Transpose() const { return f(0x2134); }                   // in "octaves" of the Octave ratio
  float osc2DetuneHz() const { return f(0x2138); }
  float noiseAmp() const { return f(0x2140); }
  float noiseAftertouch() const { return f(0x2144); }                 // dB at full aftertouch
  float noiseTranspose() const { return f(0x2148); }                  // semitones (of O)
  float noiseResonance() const { return f(0x214c); }
  float glideMs() const { return f(0x2230); }
  int glideMode() const { return i(0x2234); }
  float outputGain() const { return f(0x2238); }                      // linear
  float velocitySens() const { return f(0x223c); }                    // -1..1
  float randomPan() const { return f(0x224c); }
  float randomAmp() const { return f(0x2250); }                       // dB range
  float oscPhase() const { return f(0x2258); }
  float oscPhaseRand() const { return f(0x225c); }
  int oscRetrigger() const { return i(0x2260); }
  float pwmPhase() const { return f(0x2264); }
  float pwmPhaseRand() const { return f(0x2268); }
  int pwmRetrigger() const { return i(0x226c); }
  float tuneMain() const { return f(0x2354); }                        // Hz for A4
  float octaveRatio() const { return f(0x2358); }                     // 2 = normal
  // 0x235c = ln(octave ratio), recomputed at the start of every host block (10068220); the stored value can be stale
  float lnOctave() const { return float(x87ln((long double)f(0x2358))); }
  float noteTuneCents(int pc) const { return f(0x2368 + 4 * pc); }    // pc 0 = C
  float bendRange() const { return f(0x2398); }
  float globalTranspose() const { return f(0x239c); }                 // octaves
  int oscMix() const { return i(0x2844); }                            // 0 normal, 1 hardsync, 2 FM
  int unisonCount() const { int n = i(0x2848); return n < 1 ? 1 : n > 16 ? 16 : n; }   // params 124..128 (v38)
  float unisonDetune() const { return f(0x284c); }                    // cents
  float unisonSpread() const { return f(0x2850); }                    // stereo spread, clamped to +-1 by the voice
  float unisonDetuneRand() const { return f(0x2854); }
  float unisonPanRand() const { return f(0x2858); }
  float keyPan() const { return f(0x2244); }
  float randomFreq() const { return f(0x2254); }      // cents
  // aftertouch (params 2, 8, 14, 16, 109)
  int aftertouchMode() const { return i(0x2240); }        // 0 ignore (value 1), 1 channel, 2 polyphonic
  float oscAftertouch() const { return f(0x213c); }       // dB at full pressure
  // velocity/pressure curve (program 0x266c, 64 floats): x = v*(1/127)f*64, linear between entries (100505fc)
  float pressureCurve(int v) const { return curve(0x266c, v); }
  float velocityCurve(int v) const { return curve(0x256c, v); }   // 1000de40, same interpolation
  float curve(int off, int v) const;
  int voiceMode() const { return i(0x2228); }   // 0 mono (new voice, others released), 1 poly, 2 legato
  int polyphony() const { return i(0x222c); }
  // pitch envelope (params 164..171): raw values; derived ratios/coefficients as the setParameter handlers compute
  // them (1004996e..10049be6) — the saved program's own derived fields can be stale
  struct PitchEnv { bool on; float startR, attackRate, peakR, decayCoef, susR, relCoef, velSens, keyTrack, keyRef; };
  PitchEnv pitchEnv(int sampleRate) const;

  EnvelopeSettings ampEnv() const { return EnvelopeSettings::fromProgram(d_.data(), 0x2018); }

  // After a chunk load the original keeps the program's saved derived fields until audio processing starts:
  // a note-on processed before the first rendered block reads them (seen with the pitch envelope start ratio
  // 0x2310). load() sets this; the host clears it after the first block.
  bool staleDerived() const { return stale_; }
  void clearStaleDerived() { stale_ = false; }
  void markStaleDerived() { stale_ = true; }
 private:
  bool stale_ = false;
  std::vector<unsigned char> d_;
  std::shared_ptr<MipSet> user_[2] = {std::make_shared<MipSet>(), std::make_shared<MipSet>()};
};

}  // namespace oatmeal
