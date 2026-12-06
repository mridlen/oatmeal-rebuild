// Oatmeal rebuild — note handler / arpeggiator (see notehandler.h)
#include "notehandler.h"
#include "x87.h"

namespace oatmeal {

using ld = long double;

namespace {
constexpr int kOn = 0x22cc;      // + slot*4: "note slot on" (slots 1..7 at 0x22d0..)
constexpr int kShift = 0x22e8;   // + slot*4: semitone shift (slots 1..7 at 0x22ec..)
inline int32_t ftolI(ld x) { return int32_t(int64_t(x)); }
}

void NoteHandler::init() {
  std::memset(m_, 0, sizeof m_);
  for (int k = 0; k < 32; k++) m_[QUEUE + 4 * k] = -1;
  m_[PREV_DIR] = 1; m_[DIR] = 1;
  m_[CUR] = m_[IDX] = m_[PREV_IDX] = -1;
}

void NoteHandler::allNotesOff() {   // FUN_1000dd10
  m_[SLOT] = m_[PREV_SLOT] = 0;
  m_[PREV_STEP] = 0;
  setRestart(false); setForce(false);
  if (vm_) vm_->stopAll();
  for (int k = 0; k < 32; k++) m_[QUEUE + 4 * k] = -1;
  m_[COUNT] = 0; m_[TS_NEXT] = 0; m_[NOTE_STEP] = 0;
  setPhase(0.0); m_[STEP] = 0;
  m_[PREV_DIR] = 1; m_[DIR] = 1;
  m_[CUR] = m_[IDX] = m_[PREV_IDX] = -1;
}

void NoteHandler::queue(int note, float detune, int vel, int offset) {   // FUN_1000dbf0
  int k = 0;
  for (; k < 32; k++) if (m_[QUEUE + 4 * k] < 1) break;   // (sic: a queued note 0 counts as a free slot)
  if (k == 32) {
    int best = 0x1fffffff; k = 0;
    for (int j = 0; j < 32; j++) if (m_[QUEUE + 4 * j + 3] < best) { k = j; best = m_[QUEUE + 4 * j + 3]; }
  }
  int32_t* q = &m_[QUEUE + 4 * k];
  q[0] = note; std::memcpy(&q[1], &detune, 4); q[2] = vel; q[3] = offset;
}

void NoteHandler::hold(const Patch& p, int note, float detune, int vel) {   // FUN_1000e0f0
  if (note < 0) return;
  if (vel == 0) { unhold(p, note); return; }
  const int cnt = m_[COUNT];
  if (cnt >= 0x80) return;
  int i = 0;
  for (; i < cnt; i++) {
    if (m_[NOTE + i] == note) return;
    if (note <= m_[NOTE + i]) break;
  }
  // the original shifts notes, velocities and timestamps only (not the detune or per-key note slot)
  for (int j = cnt; j > i; j--) { m_[NOTE + j] = m_[NOTE + j - 1]; m_[VEL + j] = m_[VEL + j - 1]; m_[TS + j] = m_[TS + j - 1]; }
  if (i <= m_[IDX]) m_[IDX]++;
  if (i <= m_[PREV_IDX]) m_[PREV_IDX]++;
  m_[NOTE + i] = note; setF(DETUNE + i, detune); m_[VEL + i] = vel; m_[KEY_SLOT + i] = 0;
  m_[TS + i] = m_[TS_NEXT]++;
  m_[COUNT]++;
}

void NoteHandler::unhold(const Patch& p, int note) {   // FUN_1000e210
  const int cnt = m_[COUNT];
  if (cnt > 0) {
    int i = 0;
    while (i < cnt && m_[NOTE + i] != note) i++;
    if (i < cnt) {
      if (i < m_[IDX] || (m_[IDX] == i && i == cnt - 1)) m_[IDX]--;
      if (i < m_[PREV_IDX] || (m_[PREV_IDX] == i && i == cnt - 1)) m_[PREV_IDX]--;
      m_[COUNT] = cnt - 1 < 0 ? 0 : cnt - 1;
      for (; i < m_[COUNT]; i++) { m_[NOTE + i] = m_[NOTE + i + 1]; m_[VEL + i] = m_[VEL + i + 1]; m_[TS + i] = m_[TS + i + 1]; }
    }
    // arp off: re-trigger the held key with the oldest timestamp that has no key-down voice (amp sustain > 0.001 or
    // voice mode != poly), if the released key had a key-down voice or was not flagged released
    if (p.i(0x227c) == 0 && vm_) {
      const int key = note & 0xff;
      if ((vm_->keyHasHeldVoice(key) || !vm_->keyReleased(key)) && (p.f(0x204c) > 0.001f || p.voiceMode() != 1)) {
        int best = -1; uint32_t bestTs = 0xffffffffu;
        for (int k = 0; k < m_[COUNT]; k++)
          if (!vm_->keyHasHeldVoice(m_[NOTE + k] & 0xff) && uint32_t(m_[TS + k]) <= bestTs) { best = k; bestTs = uint32_t(m_[TS + k]); }
        if (best >= 0) {
          m_[TS + best] = m_[TS_NEXT]++;
          dd90(p, m_[NOTE + best], m_[VEL + best], 0.f);
        }
      }
    }
    if (m_[COUNT] > 0) return;
  }
  m_[COUNT] = 0; m_[SLOT] = 0; m_[PREV_SLOT] = 0;
}

bool NoteHandler::noteEntry(const Patch& p, int note, float detune, int vel) {   // FUN_1000df20 (offset 0)
  hold(p, note, detune, vel);
  if (vel > 0 && m_[COUNT] == 1) { setRestart(true); m_[SLOT] = 0; m_[PREV_SLOT] = 0; }
  const int mode = p.i(0x227c);
  if (mode == 0) { dd90(p, note, vel, detune); return true; }
  if (vel == 0) {
    if (mode > 3) dd90(p, note, 0, 0.f);
    return false;
  }
  if (mode <= 3 || m_[PREV_STEP] == 0) return false;
  // arp modes 4 / 5 while the pattern is on a note step: the new key sounds at once
  if (mode == 4) {
    dd90(p, note, vel, detune);
    for (int k = 1; k <= 7; k++) if (p.i(kOn + 4 * k)) dd90(p, note + 0x100 * k, vel, detune + p.f(kShift + 4 * k));
    return true;
  }
  if (m_[SLOT] > 0) {
    while (p.i(kOn + 4 * m_[SLOT]) == 0 && m_[SLOT] < 8) m_[SLOT]++;
    if (m_[SLOT] > 7) m_[SLOT] = 0;
  }
  const int s = m_[SLOT];
  if (s < 1) dd90(p, note, vel, 0.f);
  else dd90(p, s * 0x100 + note, vel, detune + p.f(kShift + 4 * s));
  return true;
}

void NoteHandler::advance(const Patch& p, int n) {   // AdvanceEvents_block
  for (int k = 0; k < 32; k++) if (m_[QUEUE + 4 * k] >= 0) m_[QUEUE + 4 * k + 3] -= n;
  for (;;) {
    int k = 0;
    while (k < 32 && (m_[QUEUE + 4 * k] < 0 || m_[QUEUE + 4 * k + 3] > 0)) k++;
    if (k == 32) { arpStep(p, n); return; }
    const int note = m_[QUEUE + 4 * k], vel = m_[QUEUE + 4 * k + 2];
    const float detune = f(QUEUE + 4 * k + 1);
    m_[QUEUE + 4 * k] = -1;
    hold(p, note, detune, vel);
    if (vel > 0 && m_[COUNT] == 1) { setRestart(true); m_[SLOT] = 0; m_[PREV_SLOT] = 0; }
    const int mode = p.i(0x227c);
    if (mode == 0) dd90(p, note, vel, detune);
    else if (vel == 0) { if (mode > 3) dd90(p, note, 0, 0.f); }
    else if (mode > 3 && m_[PREV_STEP] != 0) {
      if (mode == 4) {
        dd90(p, note, vel, detune);
        for (int s = 1; s <= 7; s++) if (p.i(kOn + 4 * s)) dd90(p, note + 0x100 * s, vel, detune + p.f(kShift + 4 * s));
      } else {
        if (m_[SLOT] > 0) {
          while (p.i(kOn + 4 * m_[SLOT]) == 0 && m_[SLOT] < 8) m_[SLOT]++;
          if (m_[SLOT] > 7) m_[SLOT] = 0;
        }
        const int s = m_[SLOT];
        if (s < 1) dd90(p, note, vel, detune);
        else dd90(p, s * 0x100 + note, vel, detune + p.f(kShift + 4 * s));
      }
    }
  }
}

void NoteHandler::arpStep(const Patch& p, int n) {   // 1000e4d2
  const int mode = p.i(0x227c);
  if (mode == 0) return;
  // step length in samples
  ld len = p.f(0x2288);
  if (p.i(0x2284) != 0) {   // quantize: whole steps, or 1/k
    if (3.0L * len < 2.0L) len = 1.0L / (ld)ftolI(1.0L / len + 0.5L);
    else len = ftolI(len + 0.5L);
  }
  const ld sr = vm_ ? vm_->context().sampleRate : 44100, spq = vm_ ? vm_->context().samplesPerQuarter : 0.0;
  static const double kQ[18] = {0, 0, 0, 0.1, 1.0 / 12, 0.125, 0.2, 1.0 / 6, 0.25, 0.4, 1.0 / 3, 0.5, 0.8,
                                2.0 / 3, 1, 1.6, 4.0 / 3, 2};
  switch (const int u = p.i(0x2280)) {
    case 0: len = len * sr * (ld)0.001; break;
    case 1: len = len * sr * (ld)0.01; break;
    case 2: len = len * sr; break;
    case 14: len = len * spq; break;
    case 17: len = len * spq; len = len + len; break;
    default: if (u >= 3 && u <= 16) len = len * spq * (ld)kQ[u]; break;
  }
  if (len < 1.0L) len = 1.0L;
  if (restart()) {
    setRestart(false);
    m_[DIR] = 0; setPhase(0.0); m_[STEP] = 0;
  } else {
    const ld ph = (ld)(uint64_t)(uint32_t)n + (ld)phase();
    setPhase(double(ph));
    if (ph >= len) setPhase(double(ph - (ld)ftolI(ph / len) * len));
    else if (!force()) return;
  }
  if (m_[STEP] > p.i(0x22cc)) m_[STEP] = 0;
  if (m_[STEP] > 15 || m_[STEP] < 0) m_[STEP] = 0;
  const int s = p.i(0x228c + 4 * m_[STEP]);
  auto slotSkip = [&](int& slot) {   // move to the next enabled note slot (0 = the key itself)
    if (slot > 0) {
      while (p.i(kOn + 4 * slot) == 0 && slot < 8) slot++;
      if (slot > 7) slot = 0;
    }
  };
  if (mode > 3) {
    const int cnt = m_[COUNT];
    if (s == 0) {
      for (int i = 0; i < m_[COUNT]; i++) dd90(p, m_[NOTE + i], 0, 0.f);
    } else if (mode == 4) {
      if (m_[PREV_STEP] == 0)
        for (int i = 0; i < cnt; i++) {
          dd90(p, m_[NOTE + i], m_[VEL + i], f(DETUNE + i));
          for (int k = 1; k <= 7; k++)
            if (p.i(kOn + 4 * k)) dd90(p, m_[NOTE + i] + 0x100 * k, m_[VEL + i], p.f(kShift + 4 * k) + f(DETUNE + i));
        }
    } else {
      if (s == 7) m_[SLOT] = m_[PREV_SLOT];
      slotSkip(m_[SLOT]);
      if (m_[SLOT] != m_[PREV_SLOT] || m_[PREV_STEP] == 0) {
        for (int i = 0; i < m_[COUNT]; i++) dd90(p, m_[NOTE + i], 0, 0.f);
        const int sl = m_[SLOT];
        for (int i = 0; i < m_[COUNT]; i++) {
          if (sl == 0) dd90(p, m_[NOTE + i], m_[VEL + i], f(DETUNE + i));
          else dd90(p, sl * 0x100 + m_[NOTE + i], m_[VEL + i], p.f(kShift + 4 * sl) + f(DETUNE + i));
        }
      }
      m_[PREV_SLOT] = m_[SLOT];
      if (++m_[SLOT] > 7) m_[SLOT] = 0;
    }
  } else if (s == 0) {
    if (m_[CUR] >= 0) dd90(p, m_[CUR], 0, 0.f);
  } else {
    // choose the key
    const int cnt = m_[COUNT];
    int sel = -1;
    auto rnd = [&]() { return rand_ ? rand_->next() : 0; };
    auto at = [&](int i) { return m_[NOTE + i]; };
    if (cnt >= 1) {
      int& idx = m_[IDX]; int& pidx = m_[PREV_IDX]; int& dir = m_[DIR]; int& pdir = m_[PREV_DIR];
      switch (s) {
        case 1: case 2: case 3: case 4: {
          const int d = s <= 2 ? 1 : -1;
          pdir = dir; dir = d; pidx = idx; idx += d;
          if (s == 1 || s == 3) { if (idx >= cnt || idx < 0) idx = d > 0 ? 0 : cnt - 1; }
          else if (idx >= cnt) idx = cnt - 1;
          else if (idx < 0) idx = 0;
          sel = at(idx);
          break;
        }
        case 7: sel = m_[CUR]; break;
        case 8: {
          if (dir == 0) dir = (rnd() & 1) * 2 - 1;
          const int i = idx + dir;
          pdir = dir; pidx = idx; idx = i;
          if (i >= cnt) idx = 0; else if (i < 0) idx = cnt - 1;
          sel = at(idx);
          break;
        }
        case 9: {
          if (dir == 0) dir = (rnd() & 1) * 2 - 1;
          pidx = idx;
          const int i = idx + dir;
          pdir = dir; idx = i;
          if (i >= cnt) { idx = cnt - 2; dir = -1; if (idx < 0) idx = 0; }
          else if (i < 0) { dir = 1; idx = cnt < 2 ? 0 : 1; }
          sel = at(idx);
          break;
        }
        case 10: case 11: case 12: {
          const int j = pidx;
          if (j >= 0 && j < cnt) {
            const int t = idx;
            if (s == 10) {
              idx = j; sel = at(j); pidx = t; std::swap(dir, pdir);
            } else {
              idx = s == 11 ? (j + 1 >= cnt ? 0 : j + 1) : (j - 1 < 0 ? cnt - 1 : j - 1);
              sel = at(idx);
              const int u = dir; pidx = t; dir = -pdir; pdir = u;
            }
          } else {   // no previous key: repeat
            sel = m_[CUR]; pidx = idx; pdir = 1; dir = 1;
          }
          break;
        }
        case 13: pdir = dir; dir = 1; pidx = idx; idx = cnt - 1; sel = at(cnt - 1); break;
        case 14: pdir = dir; dir = -1; pidx = idx; idx = 0; sel = at(0); break;
        case 5: case 6: {
          pdir = dir;
          const int d = (rnd() & 1) * 2 - 1;
          const int i = idx + d;
          dir = d; pidx = idx; idx = i;
          if (i >= cnt) idx = s == 5 ? 0 : cnt - 1;
          else if (i < 0) idx = s == 5 ? cnt - 1 : 0;
          sel = at(idx);
          break;
        }
        default: {   // 15: random key
          pdir = dir; pidx = idx;
          const int r = rnd();
          const int i = ftolI((ld)r * (ld)(cnt - 1) * (ld)3.0517578125e-05f + (ld)0.5f);
          idx = i < 0 ? 0 : i >= cnt ? cnt - 1 : i;
          sel = at(idx);
          dir = idx > pidx ? 1 : idx == pidx ? 0 : -1;
          break;
        }
      }
    }
    const int idx = m_[IDX];
    const int vel = m_[VEL + idx];   // (idx -1 reads the last detune slot, as the original)
    const float det = f(DETUNE + idx);
    const bool mono = p.voiceMode() == 2;   // legato: the previous note is not released first
    if (mode == 3) {   // the key and all enabled note slots together
      if ((!mono || sel == -1) && m_[CUR] != sel && m_[CUR] >= 0) dd90(p, m_[CUR], 0, 0.f);
      if ((m_[CUR] != sel && sel >= 0) || m_[PREV_STEP] == 0) {
        dd90(p, sel, vel, det);
        for (int k = 1; k <= 7; k++) if (p.i(kOn + 4 * k)) dd90(p, sel + 0x100 * k, vel, det + p.f(kShift + 4 * k));
      }
      m_[CUR] = sel;
    } else {
      float shift = 0.f;
      if (idx >= 0 && idx < 0x80 && (p.i(0x22d0) || p.i(0x22d4) || p.i(0x22d8) || p.i(0x22dc))) {
        int& slot = mode == 1 ? m_[KEY_SLOT + idx] : m_[SLOT];   // 1: per key, 2: global rotation
        if (s == 7) {   // repeat: stay on the slot just played
          if (mode == 1) { if (m_[NOTE_STEP] && int8_t(m_[CUR]) == int8_t(sel) && --slot < 0) slot = 7; }
          else if (m_[NOTE_STEP]) slot = m_[PREV_SLOT];
          m_[NOTE_STEP] = 0;
        }
        slotSkip(slot);
        if (slot > 0) {
          if (sel >= 0) sel = (sel & 0xff) + slot * 0x100;
          shift = p.f(kShift + 4 * slot);
        }
        if (mode != 1) m_[PREV_SLOT] = slot;
        m_[NOTE_STEP] = 1;
        if (++slot > 7) slot = 0;
      }
      if ((!mono || sel == -1) && m_[CUR] != sel && m_[CUR] >= 0) dd90(p, m_[CUR], 0, 0.f);
      if (!((m_[CUR] == sel || sel < 0) && m_[PREV_STEP] != 0)) dd90(p, sel, vel, shift + det);
      m_[CUR] = sel;
    }
  }
  m_[PREV_STEP] = s;
  if (!force()) m_[STEP]++;
  else setForce(false);
}

}  // namespace oatmeal
