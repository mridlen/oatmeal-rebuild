// Compare the rebuilt wavetables + oscillator with data captured from the original Oatmeal.dll.
// usage: osc_vs_dll TABLE_DIR RENDER_DIR
//   TABLE_DIR: sine.bin saw.bin tri.bin  (oathost dumpmem)
//   RENDER_DIR: osc_w{0..3}_n{33,45,57,69,93}.wav  (oathost render, Init patch, no randomisation)
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "../src/oscillator.h"

using namespace oatmeal;

static std::vector<float> readFloats(const std::string& p) {
  std::vector<float> v; FILE* f = fopen(p.c_str(), "rb"); if (!f) return v;
  float x; while (fread(&x, 4, 1, f) == 1) v.push_back(x);
  fclose(f); return v;
}
static std::vector<float> readWavLeft(const std::string& p) {   // 32-bit float stereo, 44-byte header
  std::vector<float> all = readFloats(p), left;
  for (size_t i = 11; i + 1 < all.size(); i += 2) left.push_back(all[i]);
  return left;
}
static double db(double err, double ref) { return 20 * std::log10(err / ref + 1e-30); }

int main(int argc, char** argv) {
  if (argc < 3) { fprintf(stderr, "usage: osc_vs_dll TABLE_DIR RENDER_DIR\n"); return 2; }
  std::string td = argv[1], rd = argv[2];
  const Wavetables& wt = Wavetables::get();
  int fails = 0;
  // --- tables ---
  struct { const char* name; const float* data; size_t n; } tabs[] = {
      {"sine", wt.sine(), 32769}, {"saw", wt.saw().data.data(), MipSet::kSize}, {"tri", wt.triangle().data.data(), MipSet::kSize}};
  for (auto& t : tabs) {
    auto ref = readFloats(td + "/" + t.name + ".bin");
    if (ref.size() < t.n) { printf("table %-4s: reference missing\n", t.name); fails++; continue; }
    double e = 0; for (size_t i = 0; i < t.n; i++) e = std::max(e, double(std::fabs(ref[i] - t.data[i])));
    bool ok = e < 1e-5;
    printf("table %-4s max|err| = %.3g  %s\n", t.name, e, ok ? "OK" : "FAIL"); fails += !ok;
  }
  // --- oscillator renders ---
  const int notes[] = {33, 45, 57, 69, 93};
  for (int w = 0; w < 4; w++)
    for (int note : notes) {
      auto ref = readWavLeft(rd + "/osc_w" + std::to_string(w) + "_n" + std::to_string(note) + ".wav");
      if (ref.size() < 20000) { printf("render w%d n%d missing\n", w, note); fails++; continue; }
      Oscillator o; o.setWave(Wave(w)); o.setPhase(0);
      o.setIncrement(Oscillator::incrementFor(440.0 * std::pow(2.0, (note - 69) / 12.0), 44100.0));
      o.resetLevel(0.1f);                           // 0 dB osc level, -20 dB output gain
      std::vector<float> out(ref.size(), 0.f);
      o.renderAdd(out.data(), int(out.size()));
      double e = 0, peak = 0;
      for (size_t i = 2000; i < 20000; i++) {       // steady state (after the 0.2 ms attack)
        e = std::max(e, double(std::fabs(out[i] - ref[i]))); peak = std::max(peak, double(std::fabs(ref[i])));
      }
      bool ok = db(e, peak) < -90;
      printf("osc wave %d note %2d: max|err| = %.3g (%6.1f dB)  %s\n", w, note, e, db(e, peak), ok ? "OK" : "FAIL");
      fails += !ok;
    }
  printf(fails ? "\n%d FAILURES\n" : "\nall passed\n", fails);
  return fails != 0;
}
