// Oatmeal rebuild — the whole synth as a plugin sees it: bank + current program, MIDI in, stereo audio out.
// Drives the engine exactly like the DLL comparison tests (= the original's Render, 10068040): per host block the
// MIDI events (processEvents: notes at offset 0 now, later ones queued), then 64-sample voice chunks
// (VoiceManager::chunkSizes) each followed by NoteHandler::advance, then the master effects and output gain.
// Host blocks longer than 512 samples are processed as 512-sample blocks.
#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>
#include "effects.h"
#include "midistate.h"
#include "notehandler.h"
#include "param.h"
#include "patch.h"
#include "preset.h"
#include "rand.h"
#include "voicemanager.h"

namespace oatmeal {

class Synth {
 public:
  static constexpr int kMaxBlock = 512;
  Synth();
  void setSampleRate(int sr);
  void setTempo(double bpm);                 // host tempo (samples per quarter for synced LFOs, delay, arp)
  // MIDI event at frame `offset` of the next process() call (offsets ascending)
  void midi(int offset, uint8_t status, uint8_t d1, uint8_t d2);
  void process(float* outL, float* outR, int n);
  void seedRand(uint32_t s) { rand_.seed(s); }   // tests: reset the rand() stream like the harness hook (OAT_RAND)
  Rand& rand() { return rand_; }                  // tests
  void allNotesOff();

  // programs
  Bank& bank() { return bank_; }
  int program() const { return prog_; }
  int generation() const { return generation_; }   // bumps whenever the live program is (re)loaded
  void setProgram(int i);                    // 0..63: suspend(), then bank[i] becomes the live program
  void suspend();                            // as the original's suspend (10047b80): notes off, effects/controllers reset
  void resetProgram();                       // current slot back to the Init program (GUI "reset")
  // write n floats of program data at off (user waves 0x10/0x810, LFO shapes 0x1018/0x1818, curves 0x256c/0x266c)
  // into the current program and the live copy; user waves rebuild their oscillator tables
  void setTable(int off, const float* v, int n);
  // load a preset file / chunk of any supported kind (bank, program into the current slot, .fxb/.fxp)
  LoadResult loadChunk(const uint8_t* c, size_t n);
  std::vector<uint8_t> saveBank() { storeLive(); return saveBankChunk(bank_); }
  const Patch& patch() const { return patch_; }

  // the 342 parameters (param.h): setParameter edits the current program in the bank and the live copy, like the
  // original; getParameter / paramText read the live copy
  void setParameter(int index, float v);
  float getParameter(int index) const;
  std::string paramText(int index) const;
  std::string paramText(int index, float v) const;   // text the parameter would show at v

 private:
  struct Ev { int offset; uint8_t st, d1, d2; };
  void block(float* L, float* R, int n, size_t evBegin, size_t evEnd, int base);
  void loadLive();
  std::atomic<int> generation_{0};
  void storeLive() {}                        // parameter edits already go to the bank record too
  int sr_ = 44100, prog_ = 0;
  double bpm_ = 120.0, spq_ = 22050.0;
  Bank bank_;
  Patch patch_;
  MidiState press_;
  Rand rand_;                                // the original's single process-wide rand() stream
  VoiceManager vm_;
  NoteHandler nh_;
  Effects fx_;
  std::vector<Ev> evs_;
};

}  // namespace oatmeal
