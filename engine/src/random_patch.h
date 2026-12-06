// Oatmeal rebuild — the original's "Random" patch generator (FUN_10017450), see random_patch.cpp
#pragma once
#include <cstdint>
#include "preset.h"

namespace oatmeal {

// Asked with a tiny probability for any of the generator's decisions (the original's Yes/No message boxes): return
// true for Yes. nullptr = always No.
using RandomQuestion = bool (*)(const char* text);

// A random program for bank slot `slot` (record with name and tag, like a program chunk). Not thread safe: the
// generator state is global, as in the original.
ProgramRecord randomPatch(int slot, int sampleRate, RandomQuestion ask = nullptr);
void randomPatchSeed(uint32_t seed);   // MT19937 init_genrand(seed) (tests; otherwise seeded from /dev/urandom)
int randomHelperTest(uint32_t addr, uint32_t seed, float* table, float x, uint32_t* left);   // tests

}  // namespace oatmeal
