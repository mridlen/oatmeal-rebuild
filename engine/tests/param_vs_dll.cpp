// setParameter port vs the original: replays oathost "setdiff" output (per parameter and value, the program words the
// DLL's setParameter changed) on the same starting program.
// usage: param_vs_dll SETDIFF.txt BANK|- PROG   |   param_vs_dll --get SWEEP.tsv STEPS
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>
#include "param.h"
#include "preset.h"
using namespace oatmeal;

// getParameter vs the DLL: oathost "sweep" output (per parameter, setParameter(i, s/(steps-1)) then getParameter)
static int sweep(const char* path, int steps) {
  std::ifstream in(path);
  std::string line;
  std::getline(in, line);
  ProgramRecord r = ProgramRecord::init(0);
  int n = 0, bad = 0, last = -1, s = 0, ulp1 = 0, dispBad = 0;
  std::map<int, int> dispParams, src1, src2;
  std::map<int, int> badParams;
  while (std::getline(in, line)) {
    std::vector<std::string> f;
    std::stringstream ss(line);
    for (std::string x; std::getline(ss, x, '\t');) f.push_back(x);
    const int p = std::stoi(f[0]);
    if (p != last) { r = ProgramRecord::init(0); last = p; s = 0; }
    const float v = float(s++) / float(steps - 1);
    setParameter(r.data(), p, v);
    const float want = std::stof(f[3]), got = getParameter(r.data(), p);
    if (std::getenv("DUMP")) {   // p, v, stored (float, int), display
      const ParamDef& d = paramDef(p);
      float sf; int32_t si; std::memcpy(&sf, r.data() + d.off, 4); std::memcpy(&si, r.data() + d.off, 4);
      std::printf("%d\t%d\t%.9g\t%.9g\t%d\t%s\n", p, int(d.kind), v, sf, si, f.size() > 4 ? f[4].c_str() : "");
    }
    {
      std::string want = f.size() > 4 ? f[4] : "", got = paramDisplay(r.data(), p).substr(0, 22);
      if (!want.empty() && want[0] == ' ') want.erase(0, 1);
      if (std::getenv("DISPSRC")) {
        if (paramDisplay(r.data(), p, 1).substr(0, 22) == want) src1[p]++;
        if (paramDisplay(r.data(), p, 2).substr(0, 22) == want) src2[p]++;
      }
      if (want != got) { dispBad++; if (dispParams[p]++ < 1 && std::getenv("SHOWDISP")) std::printf("disp %d v=%g: want '%s' got '%s'\n", p, v, want.c_str(), got.c_str()); }
    }
    n++;
    int32_t wi, gi; std::memcpy(&wi, &want, 4); std::memcpy(&gi, &got, 4);
    if (wi != gi) ulp1++;
    if (std::abs(wi - gi) > 1) {   // 1 ulp: halfway cases the original rounds the other way (x87 result -> float)
      if (badParams[p]++ < 2) std::printf("get %d v=%.9g: want %.9g got %.9g\n", p, v, want, got);
      bad++;
    }
  }
  std::printf("%s: %d/%d getParameter values match within 1 ulp (%d differ by 1 ulp), %zu params differ\n", path,
              n - bad, n, ulp1, badParams.size());
  if (std::getenv("DISPSRC")) {
    std::printf("from normalised:");
    for (int q = 0; q < kNumParams; q++) if (src2[q] > src1[q]) std::printf(" %d", q);
    std::printf("\n");
  }
  std::printf("display text: %d/%d match (%zu params differ)\n", n - dispBad, n, dispParams.size());
  return bad ? 1 : 0;
}

int main(int argc, char** argv) {
  if (argc == 4 && std::strcmp(argv[1], "--get") == 0) return sweep(argv[2], std::atoi(argv[3]));
  if (argc < 4) { std::fprintf(stderr, "usage: param_vs_dll SETDIFF BANK|- PROG\n"); return 2; }
  Bank bank = initBank();
  const int prog = std::atoi(argv[3]);
  if (std::strcmp(argv[2], "-") != 0) {
    auto f = readFile(argv[2]);
    if (loadAny(f.data(), f.size(), bank, prog) != LoadResult::Ok) { std::fprintf(stderr, "cannot load %s\n", argv[2]); return 2; }
  }
  const ProgramRecord base = bank[prog];
  std::ifstream in(argv[1]);
  std::string line;
  int n = 0, bad = 0;
  std::map<int, int> badParams;
  while (std::getline(in, line)) {
    std::istringstream ss(line);
    int p; float v; ss >> p >> v;
    std::map<int, uint32_t> want, got;
    std::string w;
    while (ss >> w)
      if (w[0] == 'R') { unsigned off, val; std::sscanf(w.c_str() + 1, "%x=%x", &off, &val); if (off < 0x2860) want[off] = val; }
    ProgramRecord r = base;
    setParameter(r.data(), p, v);
    for (int o = 0; o < 0x2860; o += 4)
      if (std::memcmp(r.data() + o, base.data() + o, 4)) { uint32_t x; std::memcpy(&x, r.data() + o, 4); got[o] = x; }
    n++;
    if (got != want) {
      if (badParams[p]++ < 2) {
        std::printf("param %d v=%.9g:", p, v);
        for (auto& [o, x] : want) std::printf(" want %x=%08x", o, x);
        for (auto& [o, x] : got) std::printf(" got %x=%08x", o, x);
        std::printf("\n");
      }
      bad++;
    }
  }
  std::printf("%s: %d/%d sets match (%zu params differ)\n", argv[1], n - bad, n, badParams.size());
  return bad ? 1 : 0;
}
