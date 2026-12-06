// Oatmeal rebuild — voice manager: note handling, voice allocation, held-key list, per-chunk voice rendering.
// Ports FUN_1000df20 (arp off path), FUN_1000e0f0 / FUN_1000e210 (held keys), FUN_1000dd90 (note on/off),
// FUN_1000bc20 (allocation) and the voice loop of RenderVoices_block (1000c2e0).
//
// Voices live in a list, newest first (render order). A note-on:
//  * re-strikes a voice that holds the same key (velocity + that voice's amp-envelope position);
//  * voice mode 2 (legato): plays on the head voice (glide source = itself);
//  * otherwise takes a new voice while the list is shorter than the polyphony, else steals the voice released
//    longest ago (ties: the later one in the list), or the oldest if all keys are down; a stolen voice whose amp
//    envelope position is below 1e-4 is reset first (unless it is the head), else it continues "sounding".
//  * voice modes other than 1 (poly) then release every other voice.
// A voice is deleted in the chunk its amp envelope finishes; voices beyond the polyphony limit are dropped.
// Note ids: the low byte is the key, the arpeggiator adds slot * 0x100 for its shifted notes (same key, own voice).
// The held-key list, event queue and arpeggiator are in NoteHandler.
#pragma once
#include <list>
#include <memory>
#include <vector>
#include "midistate.h"
#include "voice.h"

namespace oatmeal {

class VoiceManager {
 public:
  void setSampleRate(int sr) { sr_ = sr; gm_[0].setSampleRate(sr); gm_[1].setSampleRate(sr); ctx_.sampleRate = sr; }
  // samples per quarter note (plugin context +8: 60 / bpm * sr, from the host's time info) for tempo-synced LFOs
  void setSamplesPerQuarter(double spq) { ctx_.samplesPerQuarter = spq; }
  void setRand(Rand* noise, Rand* main) { noiseRand_ = noise; mainRand_ = main; }
  // FUN_1000dd90: note id on with velocity 0..127 and a semitone detune, or (velocity 0) off: releases every voice
  // whose key (low byte) matches
  void note(const Patch& p, int id, int velocity, float detune) {
    if (velocity == 0) release(p, id); else play(p, id, velocity, detune);
  }
  bool keyHasHeldVoice(int key) const {   // a key-down voice with exactly this id
    for (auto& v : voices_) if (v->note() == key && v->held()) return true;
    return false;
  }
  bool keyReleased(int key) const { return keyReleased_[key & 0xff] != 0; }
  const LfoContext& context() const { return ctx_; }
  // FUN_1000c1e0 "vm_stopall" (all notes off): voices deleted at once
  void stopAll();
  // one chunk (<= 96 samples, see chunkSizes), added into outL/outR
  // returns true if a voice rendered (1000da2a: the plugin's "signal" flag for the effects)
  bool render(const Patch& p, const MidiState& midi, float* outL, float* outR, int n);
  // 10068563: how the plugin splits a host block of B samples into voice chunks: ((B-129)>>6)+1 chunks of 64 when
  // B > 128, then the rest r: one chunk of r if r <= 96, else 64 + (r - 64). Writes the sizes, returns the count.
  static int chunkSizes(int B, int* out) {
    int k = 0;
    if (B > 128) { const int c = ((B - 129) >> 6) + 1; for (int i = 0; i < c; i++) out[k++] = 64; B -= c * 64; }
    if (B > 96) { out[k++] = 64; B -= 64; }
    if (B > 0) out[k++] = B;
    return k;
  }
  // the global LFOs' constructors (manager ctor) draw r0, r1 each from the process rand() state; in a fresh process they
  // are its first 4 calls (seed 1), which is what render() uses unless this was called first
  void initGlobalLfos(Rand* r) { glfo_[0].init(false, r); glfo_[1].init(true, r); glfoInit_ = true; }
  int activeVoices() const { return int(voices_.size()); }
 private:
  void play(const Patch& p, int note, int velocity, float detune);   // FUN_1000dd90, velocity > 0
  void release(const Patch& p, int note);                           // FUN_1000dd90, velocity 0
  void allocate(const Patch& p, double freq, int note, float vel);  // FUN_1000bc20
  Voice* newVoice(const Patch& p);
  int sr_ = 44100;
  // global modulation (manager +0x31c / +0x33c mod envelopes, +0x35c / +0x374 LFOs (ctor: no rand stream here),
  // +0x598 / +0x59c scaled global mod envelope values, +0x594 previous global LFO 2 value)
  Envelope gm_[2];
  Lfo glfo_[2];
  bool glfoInit_ = false;
  float gmval_[2] = {0.f, 0.f}, glfo2_ = 0.f;
  LfoContext ctx_;
  Rand* noiseRand_ = nullptr, *mainRand_ = nullptr;
  std::list<std::unique_ptr<Voice>> voices_;   // front = list head
  unsigned char keyReleased_[256] = {};         // per-key flag (manager + note)
};

}  // namespace oatmeal
