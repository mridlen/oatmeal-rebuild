// oathost: minimal headless VST 2.x host for reverse-engineering Oatmeal.dll under Wine.
// Build: i686-w64-mingw32-g++ -O2 -static -o oathost.exe oathost.cpp
//
// Commands (FILE may be .omb bank, .omp program, or "-" for the plugin's factory bank):
//   oathost DLL info
//   oathost DLL params FILE PROG|all OUT.tsv    name/label/display/value of every parameter
//   oathost DLL sweep  FILE PROG STEPS OUT.tsv  display text for each param across 0..1 in STEPS steps
//   oathost DLL savechunk FILE PROG OUT.omp [idx=value ...]   save program (with overrides) as preset chunk
//   oathost DLL render FILE PROG EVENTS OUT.wav [SR] [TAIL_SEC] [idx=value ...]
//        EVENTS: text lines "start_sec note velocity dur_sec" (# comments ok)
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <cstdint>
#include <vector>
#include <string>
#include <algorithm>

// ---- minimal VST 2.x ABI (32-bit) ----
struct AEffect;
typedef intptr_t (__cdecl *AudioMasterCB)(AEffect*, int32_t, int32_t, intptr_t, void*, float);
typedef intptr_t (__cdecl *DispatcherProc)(AEffect*, int32_t, int32_t, intptr_t, void*, float);
typedef void     (__cdecl *ProcessProc)(AEffect*, float**, float**, int32_t);
typedef void     (__cdecl *SetParamProc)(AEffect*, int32_t, float);
typedef float    (__cdecl *GetParamProc)(AEffect*, int32_t);
typedef AEffect* (__cdecl *MainProc)(AudioMasterCB);
struct AEffect {
  int32_t magic; DispatcherProc dispatcher; ProcessProc process; SetParamProc setParameter;
  GetParamProc getParameter; int32_t numPrograms, numParams, numInputs, numOutputs, flags;
  intptr_t resvd1, resvd2; int32_t initialDelay, realQualities, offQualities; float ioRatio;
  void *object, *user; int32_t uniqueID, version; ProcessProc processReplacing, processDoubleReplacing;
  char future[56];
};
struct VstMidiEvent {
  int32_t type, byteSize, deltaFrames, flags, noteLength, noteOffset;
  char midiData[4]; char detune, noteOffVelocity, reserved1, reserved2;
};
struct VstEvents { int32_t numEvents; intptr_t reserved; VstMidiEvent* events[1024]; };
enum { effOpen = 0, effClose = 1, effSetProgram = 2, effGetProgram = 3, effGetProgramName = 5,
       effGetParamLabel = 6, effGetParamDisplay = 7, effGetParamName = 8, effSetSampleRate = 10,
       effSetBlockSize = 11, effMainsChanged = 12, effGetChunk = 23, effSetChunk = 24,
       effProcessEvents = 25 };

static float g_sr = 44100.f; static int g_block = 512;
// optional host tempo (env OAT_BPM): audioMasterGetTime returns a VstTimeInfo with tempo (+0x20) and kVstTempoValid (0x400)
struct VstTimeInfo { double samplePos, sampleRate, nanoSeconds, ppqPos, tempo, barStartPos, cycleStartPos, cycleEndPos;
                     int32_t timeSigNumerator, timeSigDenominator, smpteOffset, smpteFrameRate, samplesToNextClock, flags; };
static VstTimeInfo g_time;
static intptr_t __cdecl hostCB(AEffect*, int32_t op, int32_t, intptr_t, void* ptr, float) {
  switch (op) {
    case 1: return 2300;                       // audioMasterVersion
    case 16: return (intptr_t)g_sr;            // audioMasterGetSampleRate
    case 17: return g_block;                   // audioMasterGetBlockSize
    case 23: return 1;                         // audioMasterGetCurrentProcessLevel: user
    case 32: if (ptr) strcpy((char*)ptr, "oathost"); return 1;
    case 33: if (ptr) strcpy((char*)ptr, "oathost"); return 1;
    case 7: {                                  // audioMasterGetTime: only with OAT_BPM (else no transport)
      const char* b = getenv("OAT_BPM"); if (!b) return 0;
      memset(&g_time, 0, sizeof g_time); g_time.sampleRate = g_sr; g_time.tempo = atof(b);
      g_time.timeSigNumerator = g_time.timeSigDenominator = 4; g_time.flags = 0x400; return (intptr_t)&g_time;
    }
    default: return 0;
  }
}
static void die(const char* m) { fprintf(stderr, "error: %s\n", m); exit(1); }
static std::vector<char> readFile(const char* p) {
  FILE* f = fopen(p, "rb"); if (!f) die("cannot open input file");
  std::vector<char> b; char t[65536]; size_t n;
  while ((n = fread(t, 1, sizeof t, f)) > 0) b.insert(b.end(), t, t + n);
  fclose(f); return b;
}
static AEffect* g_e; static HMODULE g_mod;
// --- optional rand() hook (env OAT_RAND=seed): replaces the plugin's msvcrt rand import with an MSVC-identical LCG
//     that is reset to `seed` when rendering starts; OAT_RANDLOG=file logs "block caller_rva" for every call.
static uint32_t g_randState = 1; static FILE* g_randLog = nullptr; static long g_block_no = -1;
// OAT_RANDSPLIT=1: calls from the noise generator (FUN_1000f310) use their own stream (same seed).
static uint32_t g_noiseState = 1; static bool g_split = false;
static int __cdecl hookRand() {
  uintptr_t rva = (uintptr_t)__builtin_return_address(0) - (uintptr_t)g_mod;
  if (g_randLog) fprintf(g_randLog, "%ld %lx\n", g_block_no, (unsigned long)rva);
  uint32_t& st = (g_split && rva >= 0xf310 && rva < 0xf800) ? g_noiseState : g_randState;
  st = st * 214013u + 2531011u;
  return (int)((st >> 16) & 0x7fff);
}
// MT draw trace (OAT_MTLOG=file): the DLL's MTRand entry points replaced by equivalents that log "rva value" per draw
static FILE* g_mtLog = nullptr;
static uint32_t mtDraw(uint32_t* st, void* ra) {
  uint32_t*& next = *(uint32_t**)(st + 0x270); int& left = *(int*)(st + 0x271);
  if (left == 0) {
    auto tw = [](uint32_t m, uint32_t u, uint32_t v) { return m ^ (((u & 0x80000000u) | (v & 0x7fffffffu)) >> 1) ^ (-(v & 1u) & 0x9908b0dfu); };
    int i = 0;
    for (; i < 227; i++) st[i] = tw(st[i + 397], st[i], st[i + 1]);
    for (; i < 623; i++) st[i] = tw(st[i - 227], st[i], st[i + 1]);
    st[623] = tw(st[623 - 227], st[623], st[0]);
    left = 624; next = st;
  }
  left--;
  uint32_t y = *next++;
  y ^= y >> 11; y ^= (y << 7) & 0x9d2c5680u; y ^= (y << 15) & 0xefc60000u; y ^= y >> 18;
  if (g_mtLog) fprintf(g_mtLog, "%x %08x\n", (unsigned)((uintptr_t)ra - (uintptr_t)g_mod), y);
  return y;
}
static uint32_t __attribute__((thiscall)) hookMtU32(uint32_t* st) { return mtDraw(st, __builtin_return_address(0)); }
static long double __attribute__((thiscall)) hookMtReal(uint32_t* st) { return (long double)mtDraw(st, __builtin_return_address(0)) * (1.0L / 4294967296.0L); }
static uint32_t __attribute__((thiscall)) hookMtInt(uint32_t* st, uint32_t* n) {
  uint32_t m = *n; m |= m >> 1; m |= m >> 2; m |= m >> 4; m |= m >> 8; m |= m >> 16;
  uint32_t v; do v = mtDraw(st, __builtin_return_address(0)) & m; while (v > *n);
  return v;
}
// log the x argument of FUN_10015890 (octave noise wave): hook + trampoline over its 6-byte "sub esp,0x238"
static void* g_tr15890;
static void __cdecl hook15890(int h, float* w, float x) {
  if (g_mtLog) fprintf(g_mtLog, "15890x %08x %.9g\n", *(uint32_t*)&x, x);
  ((void(__cdecl*)(int, float*, float))g_tr15890)(h, w, x);
}
static void hook15890Install() {
  unsigned char* t = (unsigned char*)VirtualAlloc(0, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
  unsigned char* f = (unsigned char*)g_mod + 0x15890;
  memcpy(t, f, 6); t[6] = 0xe9; int32_t rel = (int32_t)((uintptr_t)(f + 6) - (uintptr_t)(t + 11)); memcpy(t + 7, &rel, 4);
  g_tr15890 = t;
}
// fill the stack below the caller with a 32-bit pattern (the callee's uninitialised slots then read it)
static void __attribute__((noinline)) fillStack(uint32_t v) {
  volatile uint32_t buf[0x4000];
  for (int i = 0; i < 0x4000; i++) buf[i] = v;
}
static void jmpHook(uint32_t rva, void* to) {
  unsigned char* p = (unsigned char*)g_mod + rva; DWORD old;
  VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &old);
  p[0] = 0xe9; int32_t rel = (int32_t)((uintptr_t)to - (uintptr_t)(p + 5)); memcpy(p + 1, &rel, 4);
  VirtualProtect(p, 5, old, &old);
}
static int g_answer = 7, g_questions = 0;
static int __stdcall hookMessageBox(void*, const char* text, const char*, unsigned) {
  g_questions++;
  if (getenv("OAT_SHOWQ")) fprintf(stderr, "Q: %s\n", text);
  return g_answer;
}
static void installRandHook() {
  const char* s = getenv("OAT_RAND"); if (!s || !g_mod) return;
  void** slot = (void**)((char*)g_mod + 0x7b134);           // IAT entry for msvcrt!rand
  DWORD old; VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &old);
  *slot = (void*)&hookRand; VirtualProtect(slot, sizeof(void*), old, &old);
  if (const char* lg = getenv("OAT_RANDLOG")) g_randLog = fopen(lg, "w");
}
static void resetRand() {
  if (const char* s = getenv("OAT_RAND")) g_randState = g_noiseState = (uint32_t)strtoul(s, 0, 0);
  g_split = getenv("OAT_RANDSPLIT") != nullptr;
}
static intptr_t disp(int op, int idx = 0, intptr_t v = 0, void* p = nullptr, float o = 0) {
  return g_e->dispatcher(g_e, op, idx, v, p, o);
}
static AEffect* load(const char* dll) {
  HMODULE h = LoadLibraryA(dll); if (!h) die("LoadLibrary failed"); g_mod = h;
  MainProc m = (MainProc)GetProcAddress(h, "VSTPluginMain");
  if (!m) m = (MainProc)GetProcAddress(h, "main");
  if (!m) die("no VST entry point");
  AEffect* e = m(hostCB); if (!e || e->magic != 0x56737450) die("plugin init failed");
  g_e = e;
  installRandHook();
  disp(effOpen); disp(effSetSampleRate, 0, 0, nullptr, g_sr); disp(effSetBlockSize, 0, g_block);
  return e;
}
static std::vector<char> g_chunk;   // must outlive the call (plugin may keep a pointer)
static void loadPresets(const char* file, int prog) {
  if (strcmp(file, "-") != 0) {
    g_chunk = readFile(file);
    if (g_chunk.size() >= 60 && memcmp(g_chunk.data(), "CcnK", 4) == 0) {   // .fxp / .fxb opaque chunk: unwrap like a host
      const bool fxb = memcmp(g_chunk.data() + 8, "FBCh", 4) == 0;
      if (!fxb && memcmp(g_chunk.data() + 8, "FPCh", 4) != 0) die("only opaque-chunk fxp/fxb supported");
      const size_t off = fxb ? 160 : 60;
      if (g_chunk.size() < off) die("fxb too small");
      const unsigned char* q = (const unsigned char*)g_chunk.data() + off - 4;
      size_t n = (size_t(q[0]) << 24) | (q[1] << 16) | (q[2] << 8) | q[3];
      n = std::min(n, g_chunk.size() - off);
      g_chunk = std::vector<char>(g_chunk.begin() + off, g_chunk.begin() + off + n);
    }
    if (g_chunk.size() < 16) die("file too small");
    bool bank = memcmp(g_chunk.data() + 8, "knab", 4) == 0;
    if (bank) { disp(effSetChunk, 0, (intptr_t)g_chunk.size(), g_chunk.data()); disp(effSetProgram, 0, prog); }
    else      { disp(effSetProgram, 0, prog); disp(effSetChunk, 1, (intptr_t)g_chunk.size(), g_chunk.data()); }
  } else disp(effSetProgram, 0, prog);
}
static std::string str(int op, int idx) { char b[512] = {0}; disp(op, idx, 0, b); return b; }

int main(int argc, char** argv) {
  if (argc < 3) die("usage: oathost DLL info|params|sweep|render ...");
  std::string cmd = argv[2];
  if (cmd == "render" && argc > 7) g_sr = (float)atof(argv[7]);
  AEffect* e = load(argv[1]);
  if (cmd == "info") {
    printf("programs=%d params=%d in=%d out=%d flags=0x%x version=%d\n",
           e->numPrograms, e->numParams, e->numInputs, e->numOutputs, e->flags, e->version);
    char id[5]; for (int i = 0; i < 4; i++) id[i] = ((char*)&e->uniqueID)[3 - i]; id[4] = 0; printf("id=%s\n", id);
    for (int p = 0; p < e->numPrograms; p++) { disp(effSetProgram, 0, p); printf("prog %d: %s\n", p, str(effGetProgramName, 0).c_str()); }
  } else if (cmd == "params" && argc >= 6) {
    // PROG may be "all": load the bank once and dump every program (adds a program column)
    bool all = strcmp(argv[4], "all") == 0;
    loadPresets(argv[3], all ? 0 : atoi(argv[4]));
    FILE* o = fopen(argv[5], "w"); if (!o) die("cannot write output");
    fprintf(o, "program\tprogram_name\tindex\tname\tvalue\tdisplay\tlabel\n");
    for (int p = all ? 0 : atoi(argv[4]); p < (all ? e->numPrograms : atoi(argv[4]) + 1); p++) {
      if (all) disp(effSetProgram, 0, p);
      std::string pn = str(effGetProgramName, 0);
      for (int i = 0; i < e->numParams; i++)
        fprintf(o, "%d\t%s\t%d\t%s\t%.9g\t%s\t%s\n", p, pn.c_str(), i, str(effGetParamName, i).c_str(), e->getParameter(e, i),
                str(effGetParamDisplay, i).c_str(), str(effGetParamLabel, i).c_str());
    }
    fclose(o);
  } else if (cmd == "sweep" && argc >= 7) {
    int steps = atoi(argv[5]); if (steps < 2) die("steps >= 2");
    FILE* o = fopen(argv[6], "w"); if (!o) die("cannot write output");
    fprintf(o, "index\tname\tset\tread_back\tdisplay\tlabel\n");
    for (int i = 0; i < e->numParams; i++) {
      loadPresets(argv[3], atoi(argv[4]));            // fresh state for each parameter
      float orig = e->getParameter(e, i);
      for (int s = 0; s < steps; s++) {
        float v = (float)s / (steps - 1);
        e->setParameter(e, i, v);
        fprintf(o, "%d\t%s\t%.6g\t%.9g\t%s\t%s\n", i, str(effGetParamName, i).c_str(), v, e->getParameter(e, i),
                str(effGetParamDisplay, i).c_str(), str(effGetParamLabel, i).c_str());
      }
      e->setParameter(e, i, orig);
    }
    fclose(o);
  } else if (cmd == "render" && argc >= 7) {
    loadPresets(argv[3], atoi(argv[4]));
    float tail = argc > 8 ? (float)atof(argv[8]) : 2.f;
    for (int a = 9; a < argc; a++) {                    // overrides: index=normalised_value
      int ix; float v;
      if (sscanf(argv[a], "%d=%f", &ix, &v) != 2 || ix < 0 || ix >= e->numParams) die("bad override (want idx=value)");
      e->setParameter(e, ix, v);
      fprintf(stderr, "set %d %s = %s\n", ix, str(effGetParamName, ix).c_str(), str(effGetParamDisplay, ix).c_str());
    }
    struct Ev { long frame; int status, note, vel; };
    std::vector<Ev> evs; double end = 0;
    { FILE* f = fopen(argv[5], "r"); if (!f) die("cannot open events");
      char line[256];
      while (fgets(line, sizeof line, f)) {
        double t, d; int n, v, st, d1, d2;
        // raw MIDI line: "m TIME STATUS DATA1 DATA2" (e.g. channel pressure 0xd0, poly pressure 0xa0)
        if (line[0] == 'm' && sscanf(line + 1, "%lf %i %i %i", &t, &st, &d1, &d2) == 4) {
          evs.push_back({(long)(t * g_sr + .5), st, d1, d2}); end = std::max(end, t); continue;
        }
        if (line[0] == '#' || sscanf(line, "%lf %d %d %lf", &t, &n, &v, &d) != 4) continue;
        evs.push_back({(long)(t * g_sr + .5), 0x90, n, v});
        evs.push_back({(long)((t + d) * g_sr + .5), 0x80, n, 0});
        end = std::max(end, t + d);
      }
      fclose(f); }
    std::stable_sort(evs.begin(), evs.end(), [](const Ev& a, const Ev& b) { return a.frame < b.frame; });
    long total = (long)((end + tail) * g_sr);
    disp(effMainsChanged, 0, 1);
    resetRand();
    std::vector<float> L(g_block), R(g_block), out; out.reserve(total * 2);
    std::vector<VstMidiEvent> mev(1024); VstEvents ve;
    size_t ei = 0;
    LARGE_INTEGER tq0, tq1, tqf; QueryPerformanceFrequency(&tqf); QueryPerformanceCounter(&tq0);
    for (long pos = 0; pos < total; pos += g_block) {
      int n = (int)std::min<long>(g_block, total - pos), k = 0;
      while (ei < evs.size() && evs[ei].frame < pos + n && k < 1024) {
        VstMidiEvent& m = mev[k]; memset(&m, 0, sizeof m);
        m.type = 1; m.byteSize = sizeof m; m.deltaFrames = (int)(evs[ei].frame - pos);
        m.midiData[0] = (char)evs[ei].status; m.midiData[1] = (char)evs[ei].note; m.midiData[2] = (char)evs[ei].vel;
        ve.events[k++] = &m; ei++;
      }
      g_block_no = pos / g_block;
      if (k) { ve.numEvents = k; ve.reserved = 0; disp(effProcessEvents, 0, 0, &ve); }
      float* outs[2] = {L.data(), R.data()}; float* ins[2] = {nullptr, nullptr};
      if (getenv("OAT_DUMPPENV") && (pos == 0 || pos == g_block)) {   // live pitch envelope fields 0x2308..0x233b
        const float* q = (const float*)((unsigned char*)e - 0x20 + 0x1e3398 + 0x2308);
        fprintf(stderr, "penv before block at %ld:", pos); for (int i = 1; i < 13; i++) fprintf(stderr, " %.9g", q[i]); fprintf(stderr, "\n");
      }
      e->processReplacing(e, ins, outs, n);
      for (int i = 0; i < n; i++) { out.push_back(L[i]); out.push_back(R[i]); }
    }
    QueryPerformanceCounter(&tq1);
    if (getenv("OAT_TIME")) fprintf(stderr, "render time %.1f ms\n", 1000.0 * double(tq1.QuadPart - tq0.QuadPart) / double(tqf.QuadPart));
    disp(effMainsChanged, 0, 0);
    if (g_randLog) fclose(g_randLog);
    FILE* o = fopen(argv[6], "wb"); if (!o) die("cannot write wav");
    uint32_t dataBytes = (uint32_t)(out.size() * 4), sr = (uint32_t)g_sr, br = sr * 8, riff = 36 + dataBytes;
    uint16_t fmt = 3, ch = 2, ba = 8, bits = 32; uint32_t fl = 16;
    fwrite("RIFF", 1, 4, o); fwrite(&riff, 4, 1, o); fwrite("WAVEfmt ", 1, 8, o); fwrite(&fl, 4, 1, o);
    fwrite(&fmt, 2, 1, o); fwrite(&ch, 2, 1, o); fwrite(&sr, 4, 1, o); fwrite(&br, 4, 1, o);
    fwrite(&ba, 2, 1, o); fwrite(&bits, 2, 1, o); fwrite("data", 1, 4, o); fwrite(&dataBytes, 4, 1, o);
    fwrite(out.data(), 4, out.size(), o); fclose(o);
    float peak = 0; for (float s : out) peak = std::max(peak, std::fabs(s));
    printf("rendered %ld frames, peak %.4f\n", (long)(out.size() / 2), peak);
  } else if (cmd == "dumpmem" && argc >= 6) {    // ADDR (image address, hex) LEN (bytes, hex) OUT
    uintptr_t a = strtoul(argv[3], nullptr, 16), n = strtoul(argv[4], nullptr, 16);
    const char* p = (const char*)g_mod + (a - 0x10000000);
    FILE* o = fopen(argv[5], "wb"); if (!o) die("cannot write output");
    fwrite(p, 1, n, o); fclose(o); printf("dumped 0x%lx bytes from %p (module base %p)\n", (unsigned long)n, p, (void*)g_mod);
  } else if (cmd == "savechunk" && argc >= 6) {   // save current program (preset chunk) as .omp
    loadPresets(argv[3], atoi(argv[4]));
    for (int a = 6; a < argc; a++) {                    // optional overrides: index=normalised_value
      int ix; float v;
      if (sscanf(argv[a], "%d=%f", &ix, &v) != 2 || ix < 0 || ix >= e->numParams) die("bad override (want idx=value)");
      e->setParameter(e, ix, v);
    }
    void* data = nullptr; intptr_t n = disp(effGetChunk, 1, 0, &data);
    if (n <= 0 || !data) die("getChunk failed");
    FILE* o = fopen(argv[5], "wb"); if (!o) die("cannot write output");
    fwrite(data, 1, n, o); fclose(o); printf("saved %d bytes\n", (int)n);
  } else if (cmd == "savebank" && argc >= 5) {    // FILE OUT [FILE2 ...]: load the files in order (banks, or programs into
    loadPresets(argv[3], 0);                       // slot 0), save the bank chunk
    std::vector<std::vector<char>> keep;           // the plugin may keep pointers into earlier chunks
    for (int a = 5; a < argc; a++) { keep.push_back(g_chunk); loadPresets(argv[a], 0); }
    void* data = nullptr; intptr_t n = disp(effGetChunk, 0, 0, &data);
    if (n <= 0 || !data) die("getChunk failed");
    FILE* o = fopen(argv[4], "wb"); if (!o) die("cannot write output");
    fwrite(data, 1, n, o); fclose(o); printf("saved %d bytes\n", (int)n);
  } else if (cmd == "rndfn" && argc >= 7) {      // ADDR KIND SEED OUT [X]: call a RandomPatch helper on a zeroed 512-float
    // table with the MT seeded like "random"; KIND: p = f(float*), hp = f(hwnd, float*), hpx = f(hwnd, float*, X),
    // px = f(float*, X). Writes the table (and the int result for hp) to OUT.
    uint32_t* mt = (uint32_t*)((char*)g_mod + 0x2d2950);
    mt[0] = (uint32_t)strtoul(argv[5], 0, 0);
    for (int i = 1; i < 624; i++) mt[i] = 1812433253u * (mt[i - 1] ^ (mt[i - 1] >> 30)) + i;
    mt[0x271] = 0;
    void** box = (void**)((char*)g_mod + 0x7b1f4);
    DWORD old; VirtualProtect(box, sizeof(void*), PAGE_READWRITE, &old);
    *box = (void*)&hookMessageBox; VirtualProtect(box, sizeof(void*), old, &old);
    static float t[512]; float x = argc > 7 ? (float)atof(argv[7]) : 0.f;
    void* fn = (char*)g_mod + (strtoul(argv[3], 0, 16) - 0x10000000);
    std::string k = argv[4]; int res = 0;
    if (k == "p") ((void(__cdecl*)(float*))fn)(t);
    else if (k == "hp") res = ((int(__cdecl*)(int, float*))fn)(0, t);
    else if (k == "hpx") ((void(__cdecl*)(int, float*, float))fn)(0, t, x);
    else if (k == "px") ((void(__cdecl*)(float*, float))fn)(t, x);
    FILE* o = fopen(argv[6], "wb"); if (!o) die("cannot write output");
    fwrite(t, 4, 512, o); fwrite(&res, 4, 1, o); fwrite(&mt[0x271], 4, 1, o); fclose(o);
    printf("ok, result %d, left %u\n", res, mt[0x271]);
  } else if (cmd == "random" && argc >= 6) {     // SEED COUNT OUT: RandomPatch (FUN_10017450) COUNT times from an MT19937
    // seeded with init_genrand(SEED); writes each generated record (plugin object + 0xb8, 0x2888 bytes) to OUT.
    // MessageBoxA (the random questions) answers OAT_ANSWER (default 7 = No) and is counted.
    unsigned char* obj = (unsigned char*)e - 0x20;
    uint32_t* mt = (uint32_t*)((char*)g_mod + 0x2d2950);
    mt[0] = (uint32_t)strtoul(argv[3], 0, 0);
    for (int i = 1; i < 624; i++) mt[i] = 1812433253u * (mt[i - 1] ^ (mt[i - 1] >> 30)) + i;
    mt[0x271] = 0;                                   // left = 0: first draw reloads
    void** box = (void**)((char*)g_mod + 0x7b1f4);
    DWORD old; VirtualProtect(box, sizeof(void*), PAGE_READWRITE, &old);
    *box = (void*)&hookMessageBox; VirtualProtect(box, sizeof(void*), old, &old);
    if (const char* a = getenv("OAT_ANSWER")) g_answer = atoi(a);
    if (const char* l = getenv("OAT_MTLOG")) {
      g_mtLog = fopen(l, "w");
      jmpHook(0x2c590, (void*)&hookMtU32); jmpHook(0x2c470, (void*)&hookMtReal); jmpHook(0x2c6a0, (void*)&hookMtInt);
      hook15890Install(); jmpHook(0x15890, (void*)&hook15890);
    }
    FILE* o = fopen(argv[5], "wb"); if (!o) die("cannot write output");
    void* fn = (char*)g_mod + 0x17450;
    for (int k = 0, n = atoi(argv[4]); k < n; k++) {
      obj[0xb1] = obj[0xb2] = obj[0xb3] = 0;
      if (const char* f = getenv("OAT_STACKFILL")) fillStack((uint32_t)strtoul(f, 0, 0));
      __asm__ volatile("push $0\n\tcall *%1" : : "c"(obj), "r"(fn) : "eax", "edx", "memory");
      fwrite(obj + 0xb8, 1, 0x2888, o);
    }
    fclose(o); if (g_mtLog) fclose(g_mtLog);
    printf("%d records, %d questions, slot %d, sr %d\n", atoi(argv[4]), g_questions, *(int*)(obj + 0x18), *(int*)(obj + 0x1e5bfc));
  } else if (cmd == "setdiff" && argc >= 6) {   // FILE PROG OUT [VALUES...]: per parameter and value, the memory words
    loadPresets(argv[3], atoi(argv[4]));            // setParameter changes (O = plugin object offset, R = program data offset)
    FILE* o = fopen(argv[5], "w"); if (!o) die("cannot write output");
    std::vector<float> vals;
    for (int a = 6; a < argc; a++) vals.push_back((float)atof(argv[a]));
    if (vals.empty()) { for (int s = 0; s <= 20; s++) vals.push_back(s / 20.0f);
      for (float x : {0.001f, 0.0123f, 0.123457f, 0.333333f, 0.5001f, 0.77777f, 0.9876f, 0.999f}) vals.push_back(x); }
    unsigned char* obj = (unsigned char*)e - 0x20;
    const size_t objSize = 0x2295c8;
    unsigned char* rec = *(unsigned char**)(obj + 0xa4b50) + 16 + *(int*)(obj + 0x18) * 0x2888;   // bank header + record
    std::vector<unsigned char> o0(obj, obj + objSize), r0(rec, rec + 0x2888);
    for (int i = 0; i < e->numParams; i++)
      for (float v : vals) {
        e->setParameter(e, i, v);
        fprintf(o, "%d %.9g", i, v);
        for (size_t k = 0; k < objSize; k += 4)
          if (memcmp(obj + k, &o0[k], 4)) { uint32_t w; memcpy(&w, obj + k, 4); fprintf(o, " O%zx=%08x", k, w); }
        for (size_t k = 0; k < 0x2888; k += 4)
          if (memcmp(rec + k, &r0[k], 4)) { uint32_t w; memcpy(&w, rec + k, 4); fprintf(o, " R%zx=%08x", k - 16, w); }
        fprintf(o, "\n");
        memcpy(obj, o0.data(), objSize); memcpy(rec, r0.data(), 0x2888);
      }
    fclose(o);
  } else die("bad command/arguments");
  disp(effClose);
  return 0;
}
