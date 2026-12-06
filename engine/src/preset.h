// Oatmeal rebuild — programs, banks and preset files (phase 7). Ports Oatmeal_setChunk (1004f880) /
// Oatmeal_getChunk (1004f740), the version converters FUN_10052c20..10052d40 and the fix-up FUN_10052b70.
//
// Program record (0x2888 bytes, as in the original's bank memory): 16-byte tag ("Oatmeal.prgm" as 3 little-endian
// ints + version int), 0x2860 bytes of program data (the layout of PARAMS.md), 24-byte name.
// Bank chunk: 16-byte tag ("Oatmeal.bank" + version) + 64 records = 0xa2210 bytes. The original saves version 38.
//
// Loading (setChunk) accepts versions 31-38:
//  * 38 (and, for a single program, any newer version after a confirmation): the chunk is copied as is over the
//    record (bank: over the whole bank), at most one record / bank long;
//  * 31-37: per program the old record (stride 0x2420 / 0x2428 / 0x2538 / 0x2548 / 0x2550 / 0x2870 / 0x2870) has
//    its name copied, the data block is reset to the defaults (FUN_10052d70) and the old data (a prefix of the v38
//    layout: 0x23f8 / 0x2400 / 0x2510 / 0x2520 / 0x2528 / 0x2848 / 0x2848 bytes) copied over it; for versions
//    below 35 the mod envelope targets (0x24a0, 0x2500, 4 slots each) are renumbered (a pitch-1 target was inserted at
//    7) and XY X/Y targets (0x23b8 / 0x23dc) are passed through the same kind of map (identity). The record's own tag
//    is left as it was.
//  * a bank chunk shorter than 64 records of its version is rejected ("Not enough data").
// Defaults: the engine takes the data block of the original's fresh Init program, which is what FUN_10052d70
// writes (all of it except the last word, data + 0x285c, which keeps the slot's previous value); a fresh slot holds
// it, named "Init N".
//
// .fxp / .fxb: standard VST 2 opaque-chunk files ('CcnK' + 'FPCh' / 'FBCh', fxID 'FzOm') around those chunks.
#pragma once
#include <cstdio>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace oatmeal {

struct ProgramRecord {
  static constexpr size_t kSize = 0x2888, kData = 0x10, kDataSize = 0x2860, kName = 0x2870, kNameSize = 24;
  std::array<uint8_t, kSize> b{};
  const uint8_t* data() const { return b.data() + kData; }
  uint8_t* data() { return b.data() + kData; }
  std::string name() const;
  void setName(const std::string& s);
  int version() const;
  static ProgramRecord init(int slot = 0);   // fresh slot: defaults, "Init <slot>"
};

using Bank = std::array<ProgramRecord, 64>;
Bank initBank();

enum class LoadResult { Ok, BadMagic, BadVersion, TooShort, NewerVersion };
const char* toString(LoadResult r);

// setChunk(isPreset = 1) into one slot. A newer-than-38 program chunk is loaded raw only if acceptNewer (the original
// asks the user), else NewerVersion is returned and nothing changes.
LoadResult loadProgramChunk(const uint8_t* c, size_t n, ProgramRecord& slot, bool acceptNewer = true);
// setChunk(isPreset = 0)
LoadResult loadBankChunk(const uint8_t* c, size_t n, Bank& bank);
// Either kind, detected from the tag ("Oatmeal.prgm" goes into bank[slot]); .fxp / .fxb wrappers are unwrapped.
LoadResult loadAny(const uint8_t* c, size_t n, Bank& bank, int slot, bool* wasBank = nullptr);

// getChunk: version 38 chunks, byte-compatible with the original plugin
std::vector<uint8_t> saveProgramChunk(const ProgramRecord& r);
std::vector<uint8_t> saveBankChunk(const Bank& b);
std::vector<uint8_t> saveFxp(const ProgramRecord& r);
std::vector<uint8_t> saveFxb(const Bank& b, int currentProgram = 0);

// .fxp / .fxb opaque chunk: returns false if c is not one (or is truncated before the chunk)
bool unwrapFx(const uint8_t* c, size_t n, const uint8_t*& chunk, size_t& chunkSize, bool& isBank);

std::vector<uint8_t> readFile(const std::string& path);
std::FILE* openFile(const std::string& utf8Path, const char* mode);   // fopen; UTF-8 paths on Windows too

}  // namespace oatmeal
