// oatpreset — Oatmeal preset utility (uses the engine's loader, i.e. what the original plugin's setChunk does)
//   oatpreset params FILE [PROGRAM]     normalised parameter values
//   oatpreset list FILE                 program names (FILE: .omb .omp .fxb .fxp oatmealprs.dat, versions 31-38)
//   oatpreset convert IN OUT [PROGRAM]  write OUT as a version 38 .omb / .omp / .fxb / .fxp (by extension);
//                                       a program output takes PROGRAM (default 0) of a bank input
#include <cstdio>
#include <cstdlib>
#include <string>
#include "../src/param.h"
#include "../src/preset.h"
using namespace oatmeal;

static std::string ext(const std::string& p) {
  const auto d = p.rfind('.');
  std::string e = d == std::string::npos ? "" : p.substr(d + 1);
  for (auto& ch : e) ch = char(tolower(ch));
  return e;
}

int main(int argc, char** argv) {
  if (argc < 3) { fprintf(stderr, "usage: oatpreset list FILE | params FILE [PROGRAM] | convert IN OUT [PROGRAM]\n"); return 2; }
  const std::string cmd = argv[1];
  const auto in = readFile(argv[2]);
  if (in.empty()) { fprintf(stderr, "cannot read %s\n", argv[2]); return 1; }
  Bank bank = initBank();
  bool isBank = false;
  const LoadResult r = loadAny(in.data(), in.size(), bank, 0, &isBank);
  if (r != LoadResult::Ok) { fprintf(stderr, "%s: %s\n", argv[2], toString(r)); return 1; }
  if (cmd == "list") {
    for (int i = 0; i < (isBank ? 64 : 1); i++) printf("%2d  %s\n", i, bank[i].name().c_str());
    return 0;
  }
  if (cmd == "params") {   // params FILE [PROGRAM]: index, normalised value (as the host sees it) for every parameter
    const int prog = argc >= 4 ? atoi(argv[3]) : 0;
    if (prog < 0 || prog > 63) { fprintf(stderr, "program must be 0..63\n"); return 2; }
    for (int i = 0; i < kNumParams; i++) printf("%d\t%.9g\n", i, getParameter(bank[prog].data(), i));
    return 0;
  }
  if (cmd == "convert" && argc >= 4) {
    const std::string out = argv[3], e = ext(out);
    const int prog = argc >= 5 ? atoi(argv[4]) : 0;
    if (prog < 0 || prog > 63) { fprintf(stderr, "program must be 0..63\n"); return 2; }
    std::vector<uint8_t> o;
    if (e == "omb") o = saveBankChunk(bank);
    else if (e == "fxb") o = saveFxb(bank);
    else if (e == "omp") o = saveProgramChunk(bank[prog]);
    else if (e == "fxp") o = saveFxp(bank[prog]);
    else { fprintf(stderr, "output extension must be omb, omp, fxb or fxp\n"); return 2; }
    FILE* f = fopen(out.c_str(), "wb");
    if (!f || fwrite(o.data(), 1, o.size(), f) != o.size()) { fprintf(stderr, "cannot write %s\n", out.c_str()); return 1; }
    fclose(f);
    printf("wrote %s (%zu bytes)\n", out.c_str(), o.size());
    return 0;
  }
  fprintf(stderr, "usage: oatpreset list FILE | params FILE [PROGRAM] | convert IN OUT [PROGRAM]\n");
  return 2;
}
