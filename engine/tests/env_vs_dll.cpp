// Compare the rebuilt amp envelope (with the sine oscillator) against DLL renders.
// usage: env_vs_dll DIR CASE...   (DIR/CASE.omp = patch saved by oathost, CASE.evt = "start note vel dur", CASE.wav = DLL render)
// Model: out = sine(note) * env * 0.1 (osc 0 dB, output gain -20 dB, velocity sensitivity 0 %).
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <string>
#include <vector>
#include "../src/envelope.h"
#include "../src/oscillator.h"

using namespace oatmeal;

static std::vector<unsigned char> readBytes(const std::string& p) {
  std::vector<unsigned char> v; FILE* f = fopen(p.c_str(), "rb"); if (!f) return v;
  int c; while ((c = fgetc(f)) != EOF) v.push_back((unsigned char)c);
  fclose(f); return v;
}
static std::vector<float> readWavLeft(const std::string& p) {
  auto b = readBytes(p); std::vector<float> l;
  for (size_t i = 44; i + 8 <= b.size(); i += 8) { float v; memcpy(&v, &b[i], 4); l.push_back(v); }
  return l;
}

struct Result { double err, peak; int worstAt; };

struct Ev { long frame; bool on; };
static Result simulateEvents(const EnvelopeSettings& es0, int note, std::vector<Ev> evs, const std::vector<float>& ref,
                             std::vector<float>* outp = nullptr);
static Result simulate(const EnvelopeSettings& es0, int note, long offFrame, const std::vector<float>& ref,
                       std::vector<float>* outp = nullptr) {
  return simulateEvents(es0, note, {{0, true}, {offFrame, false}}, ref, outp);
}
static Result simulateEvents(const EnvelopeSettings& es0, int note, std::vector<Ev> evs, const std::vector<float>& ref,
                             std::vector<float>* outp) {
  EnvelopeSettings es = es0; es.update(44100);
  Envelope env; env.setSampleRate(44100);
  Oscillator osc; osc.setWave(Wave::Sine);
  osc.setIncrement(Oscillator::incrementFor(440.0 * std::pow(2.0, (note - 69) / 12.0), 44100.0));
  osc.resetLevel(0.1f);
  std::vector<float> out(ref.size(), 0.f), e(64), o(64);
  size_t ei = 0; bool sounding = false;
  for (size_t pos = 0; pos < ref.size(); pos += 64) {
    int n = int(std::min<size_t>(64, ref.size() - pos));
    // events take effect at the first block boundary at or after their frame
    while (ei < evs.size() && evs[ei].frame <= long(pos)) {
      // Re-striking a sounding key reuses its voice: phase reset (osc retrigger on), attack continues
      // smoothly from the current level (no fade). Verified against the DLL (case F).
      if (evs[ei].on) { osc.setPhase(0); env.noteOn(es, false); sounding = true; }
      else env.noteOff(es, false);
      ei++;
    }
    if (!sounding) continue;
    std::fill(o.begin(), o.end(), 0.f);
    osc.renderAdd(o.data(), n);
    if (!env.process(es, e.data(), n)) sounding = false;
    for (int i = 0; i < n; i++) out[pos + i] = o[i] * e[i];
  }
  Result r{0, 0, 0};
  for (size_t i = 0; i < ref.size(); i++) {
    double d = std::fabs(out[i] - ref[i]);
    if (d > r.err) { r.err = d; r.worstAt = int(i); }
    r.peak = std::max(r.peak, double(std::fabs(ref[i])));
  }
  if (outp) *outp = out;
  return r;
}

int main(int argc, char** argv) {
  if (argc < 3) { fprintf(stderr, "usage: env_vs_dll DIR CASE...\n"); return 2; }
  std::string dir = argv[1]; int fails = 0;
  for (int a = 2; a < argc; a++) {
    std::string c = argv[a];
    auto prog = readBytes(dir + "/" + c + ".omp");
    auto ref = readWavLeft(dir + "/" + c + ".wav");
    FILE* ev = fopen((dir + "/" + c + ".evt").c_str(), "r");
    double t, dur; int note, vel;
    if (prog.size() < 0x2888 || ref.empty() || !ev || fscanf(ev, "%lf %d %d %lf", &t, &note, &vel, &dur) != 4) {
      printf("%s: missing inputs\n", c.c_str()); fails++; if (ev) fclose(ev); continue;
    }
    fclose(ev);
    EnvelopeSettings es = EnvelopeSettings::fromProgram(prog.data() + 16, 0x2018);
    {
      std::vector<Ev> evs; FILE* f2 = fopen((dir + "/" + c + ".evt").c_str(), "r");
      double t2, d2; int n2, v2;
      while (f2 && fscanf(f2, "%lf %d %d %lf", &t2, &n2, &v2, &d2) == 4) {
        evs.push_back({long(t2 * 44100 + 0.5), true}); evs.push_back({long((t2 + d2) * 44100 + 0.5), false});
      }
      if (f2) fclose(f2);
      std::stable_sort(evs.begin(), evs.end(), [](const Ev& x, const Ev& y) { return x.frame < y.frame; });
      if (evs.size() > 2) {   // multi-note case: event mode only
        Result r = simulateEvents(es, note, evs, ref);
        double db2 = 20 * std::log10(r.err / r.peak + 1e-30); bool ok2 = db2 < -90;
        printf("case %s: %zu events, same key re-struck | max|err| %.3g (%.1f dB) at %.3fs  %s\n", c.c_str(), evs.size(),
               r.err, db2, r.worstAt / 44100.0, ok2 ? "OK" : "FAIL");
        fails += !ok2; continue;
      }
    }
    long off = long(dur * 44100 + 0.5);
    long offBlock = ((off + 63) / 64) * 64;    // note-off applied at the next 64-sample block boundary
    if (getenv("OFFSCAN"))
      for (long cand : {off / 64 * 64 - 64, off / 64 * 64, offBlock, offBlock + 64, offBlock + 128}) {
        Result r = simulate(es, note, cand, ref);
        printf("   %s off at frame %ld (event %ld): max|err| %.3g\n", c.c_str(), cand, off, r.err);
      }
    Result exact = simulate(es, note, off, ref), block = simulate(es, note, offBlock, ref);
    Result best = block.err <= exact.err ? block : exact;
    if (getenv("DUMP")) {   // write model output (best timing) as raw float32 for analysis
      std::vector<float> o; simulate(es, note, block.err <= exact.err ? offBlock : off, ref, &o);
      FILE* f = fopen((dir + "/" + c + ".model.f32").c_str(), "wb"); fwrite(o.data(), 4, o.size(), f); fclose(f);
    }
    double db = 20 * std::log10(best.err / best.peak + 1e-30);
    bool ok = db < -90;
    printf("case %s: att %.1f hold %.1f d1 %.1f bp %.3f d2 %.1f sus %.3f rel %.1f | off@%s  max|err| %.3g (%.1f dB) at %.3fs  %s\n",
           c.c_str(), es.attackMs, es.holdMs, es.decay1Ms, es.breakpoint, es.decay2Ms, es.sustain, es.releaseMs,
           block.err <= exact.err ? "block" : "exact", best.err, db, best.worstAt / 44100.0, ok ? "OK" : "FAIL");
    fails += !ok;
  }
  printf(fails ? "\n%d FAILURES\n" : "\nall passed\n", fails);
  return fails != 0;
}
