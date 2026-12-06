// Oatmeal rebuild — note handler (plugin +0x1e5c10): MIDI note entry, the 32-slot event queue, the held-key list
// and the arpeggiator. Ports FUN_1000df20 (note entry), FUN_1000dbf0 (queue insert), FUN_1000e0f0 / FUN_1000e210
// (held keys, note-off re-trigger), FUN_1000dd10 (all notes off) and AdvanceEvents_block (1000e430: queued events,
// then one arp step when due). Notes reach the voice manager through VoiceManager::note (FUN_1000dd90).
//
// The state is kept in the original's layout (int slots, index constants below) because the original reads past its
// arrays in reachable cases (e.g. the velocity of held key -1 is the last detune slot).
//
// Arp (mode 0x227c): 0 off; 1-3 step through the held keys (sorted by note) with the 16-step pattern 0x228c (step
// actions below), the "note k" shifts (on 0x22d0.., semitones 0x22ec..) rotating per key (1) or globally (2), or all
// sounding together as a chord (3); 4 the pattern gates all held keys as chords; 5 the pattern gates all held keys,
// shifted by a globally rotating note slot. Step length = step (0x2288, optionally quantized) * unit (0x2280:
// ms / cs / s / fractions of a quarter note), at least 1 sample; the step clock advances per voice chunk.
// Step actions: 0 rest, 1 up (wrap), 2 up (stop), 3 down (wrap), 4 down (stop), 5 random +-1 (wrap), 6 random +-1
// (stop), 7 repeat, 8 continue in the current direction (wrap), 9 ping-pong, 10 back to the previous key,
// 11 previous + 1, 12 previous - 1, 13 top, 14 bottom, 15 random key.
#pragma once
#include <cstdint>
#include <cstring>
#include "patch.h"
#include "rand.h"
#include "voicemanager.h"

namespace oatmeal {

class NoteHandler {
 public:
  NoteHandler() { init(); }
  void setVoiceManager(VoiceManager* vm) { vm_ = vm; }
  void setRand(Rand* r) { rand_ = r; }
  // processEvents (10050480): a note event at frame offset `offset` of the host block (velocity 0 = note-off).
  // Offset 0 is handled now, later ones are queued until advance() reaches them.
  void event(const Patch& p, int note, int velocity, int offset) {
    if (offset < 1) noteEntry(p, note, 0.f, velocity); else queue(note, 0.f, velocity, offset);
  }
  // after each voice chunk of n samples (1006891c): due queued events, then the arp clock
  void advance(const Patch& p, int n);
  // CC 123-127 (FUN_1000dd10): voices deleted, held keys / queue / arp state cleared
  void allNotesOff();
  int heldCount() const { return m_[COUNT]; }

 private:
  // int slot indices (byte offset / 4)
  enum : int {
    PREV_STEP = 0, FLAGS = 1, DIR = 2, PREV_DIR = 3, PHASE = 4, STEP = 6, CUR = 7, IDX = 8, PREV_IDX = 9,
    DETUNE = 10, VEL = 0x8a, NOTE = 0x10a, SLOT = 0x18a, PREV_SLOT = 0x18b, KEY_SLOT = 0x18c, NOTE_STEP = 0x20c,
    TS = 0x20d, TS_NEXT = 0x28d, COUNT = 0x28e, QUEUE = 0x292, SIZE = 0x292 + 4 * 32
  };
  void init();                                                          // FUN_1000dc60 (ctor)
  bool noteEntry(const Patch& p, int note, float detune, int vel);      // FUN_1000df20, offset 0
  void queue(int note, float detune, int vel, int offset);              // FUN_1000dbf0
  void hold(const Patch& p, int note, float detune, int vel);           // FUN_1000e0f0
  void unhold(const Patch& p, int note);                                // FUN_1000e210
  void arpStep(const Patch& p, int n);                                  // 1000e4d2..
  void dd90(const Patch& p, int note, int vel, float detune) { if (vm_) vm_->note(p, note, vel, detune); }
  float f(int i) const { float v; std::memcpy(&v, &m_[i], 4); return v; }
  void setF(int i, float v) { std::memcpy(&m_[i], &v, 4); }
  bool restart() const { return reinterpret_cast<const uint8_t*>(&m_[FLAGS])[0] != 0; }
  void setRestart(bool b) { reinterpret_cast<uint8_t*>(&m_[FLAGS])[0] = b; }
  bool force() const { return reinterpret_cast<const uint8_t*>(&m_[FLAGS])[1] != 0; }
  void setForce(bool b) { reinterpret_cast<uint8_t*>(&m_[FLAGS])[1] = b; }
  double phase() const { double d; std::memcpy(&d, &m_[PHASE], 8); return d; }
  void setPhase(double d) { std::memcpy(&m_[PHASE], &d, 8); }
  int32_t m_[SIZE];
  VoiceManager* vm_ = nullptr;
  Rand* rand_ = nullptr;
};

}  // namespace oatmeal
