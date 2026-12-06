// Oatmeal rebuild — synth core for the plugin shell (see synth.h)
#include "synth.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace oatmeal {

Synth::Synth() : bank_(initBank()) {
  vm_.setRand(&rand_, &rand_);   // the original's noise and main draws share one stream
  vm_.initGlobalLfos(&rand_);
  nh_.setVoiceManager(&vm_);
  nh_.setRand(&rand_);
  fx_.setRand(&rand_);
  setSampleRate(44100);
  setTempo(120.0);
  loadLive();
  fx_.reset(&patch_, &rand_);
}

void Synth::setSampleRate(int sr) {
  sr_ = sr;
  vm_.setSampleRate(sr);
  press_.setSampleRate(sr);
  fx_.setSampleRate(sr);
  setTempo(bpm_);   // samples per quarter depend on the rate
}

void Synth::setTempo(double bpm) {
  if (bpm <= 0) return;
  bpm_ = bpm;
  spq_ = double(60.0L / (long double)bpm * (long double)sr_);
  vm_.setSamplesPerQuarter(spq_);
  fx_.setSamplesPerQuarter(spq_);
}

void Synth::loadLive() {
  patch_.load(bank_[prog_].data(), ProgramRecord::kDataSize);
  generation_++;
}

// The original (10047840) suspends first, with the outgoing program still live, even when i is the current program:
// notes stop, effects reset (the chorus draws its 64 rand() values with the old program's settings), controllers clear.
void Synth::suspend() {
  nh_.allNotesOff();
  press_.suspend(patch_);
  fx_.reset(&patch_, &rand_, false);
}

void Synth::setProgram(int i) {
  if (i < 0 || i > 63) return;
  suspend();
  storeLive();
  prog_ = i;
  loadLive();
}

void Synth::resetProgram() {
  bank_[prog_] = ProgramRecord::init(prog_);
  loadLive();
}

void Synth::setTable(int off, const float* v, int n) {
  if (off < 0 || n <= 0 || off + 4 * n > ProgramRecord::kDataSize) return;
  std::memcpy(bank_[prog_].data() + off, v, size_t(n) * 4);
  std::memcpy(patch_.mutableData() + off, v, size_t(n) * 4);
  if (off < 0x1010) patch_.rebuildUserTables();
}

LoadResult Synth::loadChunk(const uint8_t* c, size_t n) {
  storeLive();
  const LoadResult r = loadAny(c, n, bank_, prog_);
  if (r == LoadResult::Ok) loadLive();
  return r;
}

void Synth::allNotesOff() { nh_.allNotesOff(); }

void Synth::setParameter(int i, float v) {
  if (i < 0 || i >= kNumParams) return;
  oatmeal::setParameter(bank_[prog_].data(), i, v);
  oatmeal::setParameter(patch_.mutableData(), i, v);
  // before the first block after a load the voices read the saved pitch envelope start ratio (Patch::staleDerived);
  // the original's setParameter for the start level (165) refreshes it in its live copy
  // handler 165 writes the start ratio (octave-ratio based) into the live copy; note-ons before the next block read it
  if (i == 165) {
    const float start = patch_.f(0x230c);
    if (start > -48.f)
      patch_.setF(0x2310, float(std::pow((long double)patch_.octaveRatio(), (long double)start * (long double)(1.0f / 12.0f))));
    patch_.markStaleDerived();
  }
}
float Synth::getParameter(int i) const { return oatmeal::getParameter(patch_.data(), i); }
std::string Synth::paramText(int i) const { return paramDisplay(patch_.data(), i); }
std::string Synth::paramText(int i, float v) const {
  std::vector<uint8_t> d(patch_.data(), patch_.data() + Patch::kDataSize);
  oatmeal::setParameter(d.data(), i, v);
  return paramDisplay(d.data(), i);
}

void Synth::midi(int offset, uint8_t status, uint8_t d1, uint8_t d2) {
  evs_.push_back({std::max(offset, 0), status, d1, d2});
}

void Synth::process(float* outL, float* outR, int n) {
  std::stable_sort(evs_.begin(), evs_.end(), [](const Ev& a, const Ev& b) { return a.offset < b.offset; });
  size_t e = 0;
  for (int base = 0; base < n; base += kMaxBlock) {
    const int len = std::min(kMaxBlock, n - base);
    size_t e1 = e;
    while (e1 < evs_.size() && evs_[e1].offset < base + len) e1++;
    block(outL + base, outR + base, len, e, e1, base);
    e = e1;
  }
  evs_.clear();
}

void Synth::block(float* L, float* R, int n, size_t evBegin, size_t evEnd, int base) {
  // processEvents (10050480)
  for (size_t k = evBegin; k < evEnd; k++) {
    const Ev& m = evs_[k];
    if (!MidiState::channelEnabled(patch_, m.st)) continue;
    if (MidiState::allNotesOff(m.st, m.d1)) { nh_.allNotesOff(); continue; }
    press_.midi(patch_, m.st, m.d1, m.d2);
    MidiState::xyControl(patch_, m.st, m.d1, m.d2);
    const int s = m.st & 0xf0;
    if (s == 0x90 || s == 0x80) nh_.event(patch_, m.d1 & 0x7f, s == 0x80 ? 0 : (m.d2 & 0x7f), m.offset - base);
  }
  patch_.clearStaleDerived();   // Render recomputes the derived values first; later (queued) note-ons see them
  press_.hostBlockStart(patch_);
  std::fill(L, L + n, 0.f);
  std::fill(R, R + n, 0.f);
  int sz[16];
  const int k = VoiceManager::chunkSizes(n, sz);
  bool signal = false;
  for (int i = 0, pos = 0; i < k; pos += sz[i++]) {
    press_.chunk(patch_, sz[i], &rand_);
    signal |= vm_.render(patch_, press_, L + pos, R + pos, sz[i]);
    nh_.advance(patch_, sz[i]);
  }
  fx_.process(patch_, L, R, n, signal, press_.cc(), press_.x(), press_.y());
  patch_.clearStaleDerived();
}

}  // namespace oatmeal
