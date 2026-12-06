// usage: preset_vs_dll DIR   — DIR/index.tsv lists "NNN <TAB> source file <TAB> ok"; DIR/NNN.bank is the bank chunk the
// original saved after loading that file into a fresh plugin (oathost savebank). The port loads the same file into
// a fresh bank and must produce the identical bank chunk. Alternatively DIR/list.tsv: "NAME <TAB> file <TAB> file..."
// (loaded in order), reference DIR/NAME.bank.
#include <cstdlib>
#include <vector>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include "../src/preset.h"
using namespace oatmeal;

int main(int argc, char** argv) {
  if (argc < 2) { fprintf(stderr, "usage: preset_vs_dll DIR\n"); return 2; }
  const std::string dir = argv[1];
  const bool list = bool(std::ifstream(dir + "/list.tsv"));
  std::ifstream idx(dir + (list ? "/list.tsv" : "/index.tsv"));
  std::string line; int files = 0, fails = 0, progs = 0;
  while (std::getline(idx, line)) {
    std::stringstream ss(line); std::string id, src, st;
    std::vector<std::string> srcs;
    std::getline(ss, id, '\t');
    if (list) { while (std::getline(ss, src, '\t')) srcs.push_back(src); }
    else {
      std::getline(ss, src, '\t'); std::getline(ss, st, '\t'); srcs.push_back(src);
      if (st != "ok") { printf("%s skipped (DLL: %s)\n", id.c_str(), st.c_str()); continue; }
    }
    const auto ref = readFile(dir + "/" + id + ".bank");
    Bank bank = initBank();
    bool wasBank = false;
    LoadResult r = LoadResult::Ok;
    for (auto f : srcs) {
      // the references name files in the original pack folder; OAT_PACK = where that pack is here (repo: assets/)
      static const std::string kPack = "/home/mridlen/Dropbox/Apps/Fuzzpilz_Oatmeal_VSTi_All-In-One_Pack";
      if (const char* pk = std::getenv("OAT_PACK"); pk && f.compare(0, kPack.size(), kPack) == 0) f = pk + f.substr(kPack.size());
      static const std::string kRoot = "/home/mridlen/re/oatmeal";   // and OAT_ROOT = this repository
      if (const char* rt = std::getenv("OAT_ROOT"); rt && f.compare(0, kRoot.size(), kRoot) == 0) f = rt + f.substr(kRoot.size());
      const auto in = readFile(f); r = loadAny(in.data(), in.size(), bank, 0, &wasBank); }
    const auto out = saveBankChunk(bank);
    files++;
    size_t diff = 0, first = 0;
    // data + 0x2058 holds a heap pointer the original leaves in every record (a fresh slot i has base + i * 0x2888):
    // address-dependent garbage, not compared
    auto masked = [](size_t i) { if (i < 16) return false; const size_t o = (i - 16) % ProgramRecord::kSize;
                                 return o >= 0x10 + 0x2058 && o < 0x10 + 0x205c; };
    for (size_t i = 0; i < std::min(out.size(), ref.size()); i++)
      if (out[i] != ref[i] && !masked(i)) { if (!diff++) first = i; }
    if (out.size() != ref.size()) diff++;
    progs += wasBank ? 64 : 1;
    if (diff) {
      fails++;
      const long rel = long(first) - 16;
      printf("FAIL %s %s (%s): %zu bytes differ, first at program %ld offset 0x%lx\n", id.c_str(), src.c_str(),
             toString(r), diff, rel / long(ProgramRecord::kSize), rel % long(ProgramRecord::kSize));
    }
  }
  printf("%d files (%d programs), %d failures\n", files, progs, fails);
  printf(fails ? "\n%d FAILURES\n" : "\nall passed\n", fails);
  return fails != 0;
}
