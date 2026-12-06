// Generic voice test: compare engine renders against DLL renders.
// usage: voice_vs_dll DIR CASE...   DIR/CASE.omp (patch from oathost savechunk), CASE.evt ("start note vel dur" lines),
//        CASE.wav (DLL render, stereo float).  Env THRESH=dB (default -90). DUMP=1 writes CASE.model.f32 (left).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "../src/voice.h"
#include "../src/midistate.h"
#include "../src/notehandler.h"
#include "../src/preset.h"
#include "../src/voicemanager.h"
#include "../src/effects.h"

using namespace oatmeal;

static std::vector<unsigned char> readBytes(const std::string& p) {
  std::vector<unsigned char> v; FILE* f = fopen(p.c_str(), "rb"); if (!f) return v;
  unsigned char b[65536]; size_t k; while ((k = fread(b, 1, sizeof b, f)) > 0) v.insert(v.end(), b, b + k);
  fclose(f); return v;
}

int main(int argc, char** argv) {
  if (argc < 3) { fprintf(stderr, "usage: voice_vs_dll DIR CASE...\n"); return 2; }
  const double thresh = getenv("THRESH") ? atof(getenv("THRESH")) : -90.0;
  std::string dir = argv[1]; int fails = 0;
  for (int a = 2; a < argc; a++) {
    std::string c = argv[a];
    auto prog = readBytes(dir + "/" + c + ".omp"), wav = readBytes(dir + "/" + c + ".wav");
    Patch patch;
    ProgramRecord rec = ProgramRecord::init(0);   // setChunk(program) into a fresh slot
    if (wav.size() < 44 || loadProgramChunk(prog.data(), prog.size(), rec) != LoadResult::Ok ||
        !patch.load(rec.data(), ProgramRecord::kDataSize)) {
      printf("%s: missing inputs\n", c.c_str()); fails++; continue;
    }
    std::vector<float> refL, refR;
    for (size_t i = 44; i + 8 <= wav.size(); i += 8) { float l, r; memcpy(&l, &wav[i], 4); memcpy(&r, &wav[i + 4], 4); refL.push_back(l); refR.push_back(r); }
    // MIDI as the host delivers it (block of 512): raw pressure lines "m TIME STATUS D1 D2" and the note-ons
    struct Midi { long frame; int st, d1, d2; };
    std::vector<Midi> midi;
    FILE* f = fopen((dir + "/" + c + ".evt").c_str(), "r"); double t, d; int nn, v;
    char line[256];
    while (f && fgets(line, sizeof line, f)) {
      int st, d1, d2;
      if (line[0] == 'm' && sscanf(line + 1, "%lf %i %i %i", &t, &st, &d1, &d2) == 4) { midi.push_back({long(t * 44100 + 0.5), st, d1, d2}); continue; }
      if (sscanf(line, "%lf %d %d %lf", &t, &nn, &v, &d) != 4) continue;
      midi.push_back({long(t * 44100 + 0.5), 0x90, nn, v}); midi.push_back({long((t + d) * 44100 + 0.5), 0x80, nn, 0});
    }
    if (f) fclose(f);
    std::stable_sort(midi.begin(), midi.end(), [](const Midi& x, const Midi& y) { return x.frame < y.frame; });
    MidiState press; press.setSampleRate(44100); press.resetXY(patch);
    size_t mi = 0;
    Rand rng(getenv("SEED") ? uint32_t(strtoul(getenv("SEED"), 0, 0)) : 1u);   // matches OAT_RAND + OAT_RANDSPLIT
    Rand mainRng(getenv("SEED") ? uint32_t(strtoul(getenv("SEED"), 0, 0)) : 1u);   // the DLL's main rand() stream (OAT_RAND)
    VoiceManager vm; vm.setSampleRate(44100); vm.setRand(&rng, &mainRng);
    NoteHandler nh; nh.setVoiceManager(&vm); nh.setRand(&mainRng);
    Effects fx; fx.setSampleRate(44100); fx.setRand(&mainRng);
    // oathost: the plugin resets the chorus twice before rendering (ctor, program load), 64 rand() draws each, from a
    // seed-1 stream that is only reset to SEED afterwards: the second reset (plugin ctor program = Init) decides the state
    static Patch ctorPatch; static bool ctorOk = false;
    if (!ctorOk) { auto ip = readBytes((getenv("OAT_ROOT") ? std::string(getenv("OAT_ROOT")) : std::string(getenv("HOME")) + "/re/oatmeal") + "/ref/dsp/init_v38.omp");
                   ctorOk = ip.size() > 16 && ctorPatch.load(ip.data() + 16, ip.size() - 16); }
    Rand preRng(1u); preRng.skip(64); fx.reset(ctorOk ? &ctorPatch : &patch, &preRng);
    bool signal = false;
    if (FILE* b = fopen((dir + "/" + c + ".bpm").c_str(), "r")) {   // host tempo (oathost OAT_BPM): 10068195
      double bpm = 0; if (fscanf(b, "%lf", &bpm) == 1) { vm.setSamplesPerQuarter(double(60.0L / (long double)bpm * 44100.0L)); fx.setSamplesPerQuarter(double(60.0L / (long double)bpm * 44100.0L)); } fclose(b);
    }
    std::vector<float> out(refL.size(), 0.f), outR(refL.size(), 0.f);
    std::vector<std::pair<size_t, int>> chunks;   // the DLL's split of each 512-sample host block
    for (size_t hb = 0; hb < out.size(); hb += 512) {
      int sz[16]; const int k = VoiceManager::chunkSizes(int(std::min<size_t>(512, out.size() - hb)), sz);
      size_t q = hb; for (int i = 0; i < k; i++) { chunks.push_back({q, sz[i]}); q += sz[i]; }
    }
    for (auto [pos, n] : chunks) {
      if (pos % 512 == 0) {
        // processEvents: channel filter; notes at offset 0 play now, later ones wait for their chunk
        for (; mi < midi.size() && midi[mi].frame < long(pos) + 512; mi++) {
          const Midi& m = midi[mi];
          if (!MidiState::channelEnabled(patch, m.st)) continue;
          const int s = m.st & 0xf0;
          if (MidiState::allNotesOff(m.st, m.d1)) { nh.allNotesOff(); continue; }
          press.midi(patch, m.st, m.d1, m.d2);
          MidiState::xyControl(patch, m.st, m.d1, m.d2);
          if (s == 0x90 || s == 0x80) {
            const int vel = s == 0x80 ? 0 : (m.d2 & 0x7f);
            nh.event(patch, m.d1 & 0x7f, vel, int(m.frame - long(pos)));
          }
        }
        press.hostBlockStart(patch);
      }
      press.chunk(patch, n, &mainRng);
      signal |= vm.render(patch, press, &out[pos], &outR[pos], n);
      nh.advance(patch, n);   // 1006891c: queued events that are due, then the arp clock
      if ((pos + n) % 512 == 0 || pos + n == out.size()) {   // end of the host block: master effects, output gain
        const size_t hb = pos - pos % 512;
        fx.process(patch, &out[hb], &outR[hb], int(pos + n - hb), signal, press.cc(), press.x(), press.y());
        signal = false;
      }
      patch.clearStaleDerived();
    }
    double err = 0, peak = 0; size_t at = 0;
    for (size_t i = 0; i < out.size(); i++) {
      double e = std::max(std::fabs(out[i] - refL[i]), std::fabs(outR[i] - refR[i]));
      if (e > err) { err = e; at = i; }
      peak = std::max(peak, double(std::fabs(refL[i])));
    }
    double db = 20 * std::log10(err / (peak + 1e-30) + 1e-30);
    bool ok = db < thresh;
    printf("%-14s max|err| %.3g (%6.1f dB) at %.4fs  peak %.4f  %s\n", c.c_str(), err, db, at / 44100.0, peak, ok ? "OK" : "FAIL");
    fails += !ok;
    if (getenv("DUMP")) { FILE* o = fopen((dir + "/" + c + ".model.f32").c_str(), "wb"); fwrite(out.data(), 4, out.size(), o); fclose(o);
      o = fopen((dir + "/" + c + ".modelR.f32").c_str(), "wb"); fwrite(outR.data(), 4, outR.size(), o); fclose(o); }
  }
  printf(fails ? "\n%d FAILURES\n" : "\nall passed\n", fails);
  return fails != 0;
}
