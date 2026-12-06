// Oatmeal rebuild — programs, banks and preset files (see preset.h)
#include "preset.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif
#include "init_program.h"

namespace oatmeal {

namespace {
constexpr uint32_t kMagic0 = 0x4f61746d, kMagic1 = 0x65616c2e, kPrgm = 0x7072676d, kBank = 0x62616e6b;
constexpr size_t kBankSize = 16 + 64 * ProgramRecord::kSize;   // 0xa2210

uint32_t rd32(const uint8_t* p) { uint32_t v; std::memcpy(&v, p, 4); return v; }
void wr32(uint8_t* p, uint32_t v) { std::memcpy(p, &v, 4); }
uint32_t rdBE(const uint8_t* p) { return (uint32_t(p[0]) << 24) | (p[1] << 16) | (p[2] << 8) | p[3]; }
void wrBE(std::vector<uint8_t>& o, uint32_t v) { for (int s = 24; s >= 0; s -= 8) o.push_back(uint8_t(v >> s)); }
void wrTag(std::vector<uint8_t>& o, const char* t) { o.insert(o.end(), t, t + 4); }

// versions 31..37: record stride, data words copied, name offset (from the record start)
struct OldFormat { int version; size_t stride, words, nameOff; };
constexpr OldFormat kOld[] = {
    {31, 0x2420, 0x8fe, 0x2408}, {32, 0x2428, 0x900, 0x2410}, {33, 0x2538, 0x944, 0x2520}, {34, 0x2548, 0x948, 0x2530},
    {35, 0x2550, 0x94a, 0x2538}, {36, 0x2870, 0xa12, 0x2858}, {37, 0x2870, 0xa12, 0x2858}};
const OldFormat* oldFormat(int v) {
  for (auto& f : kOld) if (f.version == v) return &f;
  return nullptr;
}

// FUN_10052b70: versions < 35 stored mod targets in an older numbering; mapped through FourCC codes
// (tables 0x1007dc10 / 0x1007db40, lookups FUN_10052860 / FUN_10052660)
constexpr int kEnvTargetMap[22] = {0, 1, 2, 3, 4, 5, 6, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 21};
constexpr int kXyTargetMap[18] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17};
void fixup(uint8_t* d, int version) {
  if (version > 34) return;
  for (int k = 0; k < 4; k++) {
    auto remap = [&](int off, const int* map, int n) {
      const int32_t v = int32_t(rd32(d + off + 4 * k));
      if (v >= 0 && v < n) wr32(d + off + 4 * k, uint32_t(map[v]));
    };
    remap(0x24a0, kEnvTargetMap, 22);
    remap(0x2500, kEnvTargetMap, 22);
    remap(0x23b8, kXyTargetMap, 18);
    remap(0x23dc, kXyTargetMap, 18);
  }
}

// one old-version program (src = its record start) into rec: name, defaults, old data, fix-up
void convertOld(const uint8_t* src, const OldFormat& f, ProgramRecord& rec) {
  std::memcpy(rec.b.data() + ProgramRecord::kName, src + f.nameOff, ProgramRecord::kNameSize);
  // FUN_10052d70 defaults: every data word except the last (0x285c), which keeps the slot's previous value
  std::memcpy(rec.data(), kInitProgram + ProgramRecord::kData, 0x285c);
  std::memcpy(rec.data(), src + 16, f.words * 4);
  fixup(rec.data(), f.version);
}
}  // namespace

std::string ProgramRecord::name() const {
  const char* p = reinterpret_cast<const char*>(b.data() + kName);
  return std::string(p, strnlen(p, kNameSize));
}
void ProgramRecord::setName(const std::string& s) {
  std::memset(b.data() + kName, 0, kNameSize);
  std::memcpy(b.data() + kName, s.data(), std::min(s.size(), kNameSize - 1));
}
int ProgramRecord::version() const { return int32_t(rd32(b.data() + 12)); }

ProgramRecord ProgramRecord::init(int slot) {
  ProgramRecord r;
  std::memcpy(r.b.data(), kInitProgram, kSize);
  r.setName("Init " + std::to_string(slot));
  return r;
}

Bank initBank() {
  Bank b;
  for (int i = 0; i < 64; i++) b[i] = ProgramRecord::init(i);
  return b;
}

const char* toString(LoadResult r) {
  switch (r) {
    case LoadResult::Ok: return "ok";
    case LoadResult::BadMagic: return "not an Oatmeal program or bank";
    case LoadResult::BadVersion: return "unsupported version";
    case LoadResult::TooShort: return "not enough data";
    case LoadResult::NewerVersion: return "newer version";
  }
  return "?";
}

LoadResult loadProgramChunk(const uint8_t* c, size_t n, ProgramRecord& slot, bool acceptNewer) {
  if (n > ProgramRecord::kSize) n = ProgramRecord::kSize;
  if (n < 16) return LoadResult::TooShort;
  if (rd32(c) != kMagic0 || rd32(c + 4) != kMagic1 || rd32(c + 8) != kPrgm) return LoadResult::BadMagic;
  const int v = int32_t(rd32(c + 12));
  const OldFormat* f = oldFormat(v);
  if (!f && v != 38) {
    if (v < 39) return LoadResult::BadVersion;
    if (!acceptNewer) return LoadResult::NewerVersion;
  }
  if (!f) { std::memcpy(slot.b.data(), c, n); return LoadResult::Ok; }   // 38 / newer: raw
  if (n < f->stride) return LoadResult::TooShort;
  convertOld(c, *f, slot);
  return LoadResult::Ok;
}

LoadResult loadBankChunk(const uint8_t* c, size_t n, Bank& bank) {
  if (n > kBankSize) n = kBankSize;
  if (n < 16) return LoadResult::TooShort;
  if (rd32(c) != kMagic0 || rd32(c + 4) != kMagic1 || rd32(c + 8) != kBank) return LoadResult::BadMagic;
  const int v = int32_t(rd32(c + 12));
  if (v == 38) {   // raw copy over the bank (a short chunk only replaces its prefix)
    for (size_t i = 16; i < n; i++) bank[(i - 16) / ProgramRecord::kSize].b[(i - 16) % ProgramRecord::kSize] = c[i];
    return LoadResult::Ok;
  }
  const OldFormat* f = oldFormat(v);
  if (!f) return LoadResult::BadVersion;
  if (n < 16 + 64 * f->stride) return LoadResult::TooShort;
  for (int i = 0; i < 64; i++) convertOld(c + 16 + i * f->stride, *f, bank[i]);
  return LoadResult::Ok;
}

bool unwrapFx(const uint8_t* c, size_t n, const uint8_t*& chunk, size_t& chunkSize, bool& isBank) {
  if (n < 60 || std::memcmp(c, "CcnK", 4) != 0) return false;
  if (std::memcmp(c + 8, "FBCh", 4) == 0) isBank = true;
  else if (std::memcmp(c + 8, "FPCh", 4) == 0) isBank = false;
  else return false;   // parameter-list fxp/fxb: Oatmeal never wrote them
  const size_t off = isBank ? 160 : 60;
  if (n < off) return false;
  chunk = c + off;
  chunkSize = std::min<size_t>(rdBE(c + off - 4), n - off);
  return true;
}

LoadResult loadAny(const uint8_t* c, size_t n, Bank& bank, int slot, bool* wasBank) {
  const uint8_t* ch = c; size_t cn = n; bool fxBank = false;
  unwrapFx(c, n, ch, cn, fxBank);
  if (cn < 16) return LoadResult::TooShort;
  const bool isBank = rd32(ch + 8) == kBank;
  if (wasBank) *wasBank = isBank;
  return isBank ? loadBankChunk(ch, cn, bank) : loadProgramChunk(ch, cn, bank[slot]);
}

std::vector<uint8_t> saveProgramChunk(const ProgramRecord& r) { return std::vector<uint8_t>(r.b.begin(), r.b.end()); }

std::vector<uint8_t> saveBankChunk(const Bank& b) {
  std::vector<uint8_t> o(16);
  wr32(&o[0], kMagic0); wr32(&o[4], kMagic1); wr32(&o[8], kBank); wr32(&o[12], 38);
  for (auto& r : b) o.insert(o.end(), r.b.begin(), r.b.end());
  return o;
}

std::vector<uint8_t> saveFxp(const ProgramRecord& r) {
  const auto ch = saveProgramChunk(r);
  std::vector<uint8_t> o;
  wrTag(o, "CcnK"); wrBE(o, uint32_t(60 - 8 + ch.size())); wrTag(o, "FPCh"); wrBE(o, 1); wrTag(o, "FzOm");
  wrBE(o, 1); wrBE(o, 1);
  char name[28] = {}; std::strncpy(name, r.name().c_str(), 27); o.insert(o.end(), name, name + 28);
  wrBE(o, uint32_t(ch.size()));
  o.insert(o.end(), ch.begin(), ch.end());
  return o;
}

std::vector<uint8_t> saveFxb(const Bank& b, int currentProgram) {
  const auto ch = saveBankChunk(b);
  std::vector<uint8_t> o;
  wrTag(o, "CcnK"); wrBE(o, uint32_t(160 - 8 + ch.size())); wrTag(o, "FBCh"); wrBE(o, 2); wrTag(o, "FzOm");
  wrBE(o, 1); wrBE(o, 64);
  wrBE(o, uint32_t(currentProgram)); o.resize(o.size() + 124, 0);   // fxb version 2: current program + future[124]
  wrBE(o, uint32_t(ch.size()));
  o.insert(o.end(), ch.begin(), ch.end());
  return o;
}

std::FILE* openFile(const std::string& path, const char* mode) {
#ifdef _WIN32
  auto wide = [](const char* s, size_t n) {
    std::wstring w(size_t(MultiByteToWideChar(CP_UTF8, 0, s, int(n), nullptr, 0)), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s, int(n), w.data(), int(w.size()));
    return w;
  };
  return _wfopen(wide(path.data(), path.size()).c_str(), wide(mode, std::strlen(mode)).c_str());
#else
  return std::fopen(path.c_str(), mode);
#endif
}

std::vector<uint8_t> readFile(const std::string& path) {
  std::vector<uint8_t> d;
  if (FILE* f = openFile(path, "rb")) {
    uint8_t buf[65536]; size_t k;
    while ((k = std::fread(buf, 1, sizeof buf, f)) > 0) d.insert(d.end(), buf, buf + k);
    std::fclose(f);
  }
  return d;
}

}  // namespace oatmeal
