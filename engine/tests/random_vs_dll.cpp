// random_vs_dll helpers DIR X | random REF.bin SEED SR — RandomPatch against the original (harness "rndfn" / "random")
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "preset.h"
#include "random_patch.h"
using namespace oatmeal;

int main(int argc, char** argv) {
  if (argc < 3) { std::fprintf(stderr, "usage: random_vs_dll helpers DIR X | random REF.bin SEED SR\n"); return 2; }
  int bad = 0;
  if (std::string(argv[1]) == "helpers") {
    const float x = argc > 3 ? (float)std::atof(argv[3]) : 0.6f;
    for (uint32_t a : {0x10013f80u, 0x10014ab0u, 0x10015400u, 0x10015890u, 0x10015c70u, 0x100161c0u})
      for (uint32_t seed = 1; seed <= 3; seed++) {
        char path[512]; std::snprintf(path, sizeof path, "%s/%x_%u.bin", argv[2], a, seed);
        FILE* f = std::fopen(path, "rb"); if (!f) { std::printf("%s missing\n", path); bad++; continue; }
        float ref[512]; int rres; uint32_t rleft;
        size_t ok = std::fread(ref, 4, 512, f) + std::fread(&rres, 4, 1, f) + std::fread(&rleft, 4, 1, f); std::fclose(f);
        if (ok != 514) { bad++; continue; }
        float t[512]; uint32_t left;
        const int res = randomHelperTest(a, seed, t, x, &left);
        int diff = 0; double md = 0;
        for (int i = 0; i < 512; i++) if (std::memcmp(&t[i], &ref[i], 4)) { diff++; md = std::fmax(md, std::fabs(t[i] - ref[i])); }
        const bool pass = !diff && left == rleft && (a != 0x100161c0u || res == rres);
        bad += !pass;
        std::printf("%x seed %u: %s  %d values differ (max %.3g), left %u/%u%s\n", a, seed, pass ? "ok  " : "FAIL", diff, md, left, rleft,
                    a == 0x100161c0u ? (" n " + std::to_string(res) + "/" + std::to_string(rres)).c_str() : "");
      }
  }
  if (std::string(argv[1]) == "random" && argc >= 5) {   // records generated in sequence from one seed
    FILE* f = std::fopen(argv[2], "rb"); if (!f) { std::printf("%s missing\n", argv[2]); return 1; }
    randomPatchSeed((uint32_t)std::strtoul(argv[3], nullptr, 0));
    const int sr = std::atoi(argv[4]);
    const bool verbose = argc > 5;
    std::vector<uint8_t> ref(ProgramRecord::kSize);
    const int only = argc > 6 ? std::atoi(argv[6]) : -1;
    for (int k = 0; std::fread(ref.data(), 1, ref.size(), f) == ref.size(); k++) {
      const ProgramRecord r = randomPatch(0, sr, (std::getenv("RVD_YES") && *std::getenv("RVD_YES")) ? +[](const char*) { return true; } : nullptr);
      int diff = 0, first = -1;
      for (size_t i = ProgramRecord::kName, z = 0; i < ProgramRecord::kName + ProgramRecord::kNameSize; i++)   // past the
        if (z) ref[i] = r.b[i]; else z = ref[i] == 0;   // name's NUL: stack garbage left by earlier names in the DLL
      for (int o = 0; o < ProgramRecord::kSize - 4; o += 4)   // the last word keeps the slot's previous value
        if (o == 0x2068 ? ((*(const uint32_t*)&r.b[o] ^ *(const uint32_t*)&ref[o]) & 0xff00ff00u) != 0   // 2 padding bytes
                        : std::memcmp(&r.b[o], &ref[o], 4) != 0) {
          if (first < 0) first = o;
          if (verbose && diff < 40 && (only < 0 || only == k)) {
            float a, b; std::memcpy(&a, &r.b[o], 4); std::memcpy(&b, &ref[o], 4);
            std::printf("    +0x%04x  %08x %-14g  ref %08x %g\n", o, *(const uint32_t*)&r.b[o], a, *(const uint32_t*)&ref[o], b);
          }
          diff++;
        }
      bad += diff != 0;
      std::printf("record %d \"%s\": %s  %d words differ%s\n", k, (const char*)&r.b[ProgramRecord::kName], diff ? "FAIL" : "ok  ", diff,
                  first >= 0 ? (" (first +0x" + [&] { char t[16]; std::snprintf(t, 16, "%x", first); return std::string(t); }() + ")").c_str() : "");
    }
    std::fclose(f);
  }
  return bad ? 1 : 0;
}
