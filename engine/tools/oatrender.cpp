#include <chrono>
// oatrender FILE PROGRAM EVENTS OUT.wav [SECONDS_TAIL] — offline render with the plugin's Synth (host blocks of 512)
// EVENTS: "start_sec note vel dur_sec" lines, as oathost's render
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "../src/synth.h"
using namespace oatmeal;
int main(int argc, char** argv) {
  if (argc < 5) { fprintf(stderr, "usage: oatrender FILE PROGRAM EVENTS OUT.wav [TAIL [idx=value ...]]\n"); return 2; }
  const int sr = getenv("OAT_SR") ? atoi(getenv("OAT_SR")) : 44100;   // as oathost render SR
  Synth s;
  s.setSampleRate(sr);
  const auto f = readFile(argv[1]);
  // OAT_RAND (as oathost): emulate the original's pre-render rand() use. The harness's setProgram suspends the plugin
  // (chorus reset: rand() draws 65..128 of the seed-1 stream; the constructor took 1..64) with the program live at that
  // moment: for a bank the bank's program 0 (setChunk, then setProgram); for a program file Init (setProgram, then
  // the chunk goes into the slot).
  const bool harness = getenv("OAT_RAND") != nullptr;
  const bool bank = f.size() >= 12 && (!memcmp(&f[8], "knab", 4) || (!memcmp(&f[0], "CcnK", 4) && !memcmp(&f[8], "FBCh", 4)));
  Rand pre(1u); pre.skip(64);
  if (harness) s.rand().seed(pre.state());
  if (harness && !bank) s.setProgram(atoi(argv[2]));
  if (LoadResult r = s.loadChunk(f.data(), f.size()); r != LoadResult::Ok) { fprintf(stderr, "%s\n", toString(r)); return 1; }
  if (!harness || bank) s.setProgram(atoi(argv[2]));
  for (int a = 6; a < argc; a++) {   // parameter overrides (normalised), like oathost render
    int ix; float v;
    if (sscanf(argv[a], "%d=%f", &ix, &v) == 2) s.setParameter(ix, v);
  }
  if (const char* sd = getenv("OAT_RAND")) s.seedRand(uint32_t(strtoul(sd, nullptr, 0)));   // as oathost at render start
  struct E { long fr; int st, n, v; };
  std::vector<E> ev; double end = 0;
  if (FILE* e = fopen(argv[3], "r")) {
    double t, d; int n, v; char line[256];
    while (fgets(line, sizeof line, e)) {
      int st, d1, d2;   // raw MIDI line "m TIME STATUS DATA1 DATA2" (as oathost)
      if (line[0] == 'm' && sscanf(line + 1, "%lf %i %i %i", &t, &st, &d1, &d2) == 4) {
        ev.push_back({long(t * sr + .5), st, d1, d2}); if (t > end) end = t; continue;
      }
      if (line[0] == '#' || sscanf(line, "%lf %d %d %lf", &t, &n, &v, &d) != 4) continue;   // comments

      ev.push_back({long(t * sr + .5), 0x90, n, v}); ev.push_back({long((t + d) * sr + .5), 0x80, n, 0});
      if (t + d > end) end = t + d;
    }
    fclose(e);
  }
  std::stable_sort(ev.begin(), ev.end(), [](const E& a, const E& b) { return a.fr < b.fr; });   // as oathost
  const long total = long((end + (argc > 5 ? atof(argv[5]) : 1.0)) * sr);
  std::vector<float> L(total), R(total);
  const auto t0 = std::chrono::steady_clock::now();
  for (long pos = 0; pos < total; pos += 512) {
    const int n = int(std::min<long>(512, total - pos));
    for (auto& x : ev) if (x.fr >= pos && x.fr < pos + n) s.midi(int(x.fr - pos), uint8_t(x.st), uint8_t(x.n), uint8_t(x.v));
    s.process(&L[pos], &R[pos], n);
  }
  if (getenv("OAT_TIME"))
    fprintf(stderr, "render time %.1f ms\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
  if (const char* ref = getenv("OAT_REF")) {   // compare with a reference render (float WAV, e.g. from oathost)
    const auto r = readFile(ref);
    size_t i = 12; const float* d = nullptr; size_t nd = 0;
    while (i + 8 <= r.size()) {
      uint32_t len; memcpy(&len, &r[i + 4], 4);
      if (!memcmp(&r[i], "data", 4)) { d = reinterpret_cast<const float*>(&r[i + 8]); nd = std::min<size_t>(len, r.size() - i - 8) / 4; break; }
      i += 8 + len;
    }
    double md = 0, pk = 0, se = 0, sr2 = 0; const size_t frames = std::min<size_t>(nd / 2, size_t(total));
    for (size_t k = 0; k < frames; k++) {
      const double a = L[k] - d[2 * k], b = R[k] - d[2 * k + 1];
      md = std::max({md, std::fabs(a), std::fabs(b)});
      pk = std::max({pk, std::fabs(double(d[2 * k])), std::fabs(double(d[2 * k + 1]))});
      se += a * a + b * b; sr2 += double(d[2 * k]) * d[2 * k] + double(d[2 * k + 1]) * d[2 * k + 1];
    }
    // ref peak, and the error relative to the reference (dB; -inf = identical)
    printf("%zu frames, max diff %.3g, ref peak %.4g, err/ref rms %.1f dB\n", frames, md, pk,
           se > 0 && sr2 > 0 ? 10 * std::log10(se / sr2) : -999.0);
    if (const char* w = getenv("OAT_KEEP"); w && se > 0 && sr2 > 0 && 10 * std::log10(se / sr2) > -90) {   // keep it when it differs audibly
      argv[4] = const_cast<char*>(w); goto write;
    }
    return frames > 0 && md < 1e-6 ? 0 : 1;
  }
write:
  FILE* o = fopen(argv[4], "wb");
  const uint32_t data = uint32_t(total * 8);
  auto w32 = [&](uint32_t v) { fwrite(&v, 4, 1, o); }; auto w16 = [&](uint16_t v) { fwrite(&v, 2, 1, o); };
  fwrite("RIFF", 1, 4, o); w32(36 + data); fwrite("WAVEfmt ", 1, 8, o); w32(16); w16(3); w16(2); w32(sr); w32(sr * 8); w16(8); w16(32);
  fwrite("data", 1, 4, o); w32(data);
  for (long i = 0; i < total; i++) { fwrite(&L[i], 4, 1, o); fwrite(&R[i], 4, 1, o); }
  fclose(o);
  return 0;
}
