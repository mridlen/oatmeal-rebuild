// clap_host_test PLUGIN.clap OUT.wav — loads the plugin like a host: params, program change, notes (CLAP events),
// 512-frame blocks, state save -> load round trip (second instance must render the same audio)
#include <clap/clap.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
static void* dlopen(const char* f, int) { return (void*)LoadLibraryA(f); }
static void* dlsym(void* h, const char* s) { return (void*)GetProcAddress((HMODULE)h, s); }
static const char* dlerror() { return "LoadLibrary failed"; }
#define RTLD_NOW 0
#define RTLD_LOCAL 0
#else
#include <dlfcn.h>
#endif
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

static const void* hostGetExt(const clap_host_t*, const char*) { return nullptr; }
static void hostNop(const clap_host_t*) {}
static clap_host_t kHost = {CLAP_VERSION_INIT, nullptr, "test", "", "", "1", hostGetExt, hostNop, hostNop, hostNop};

struct Events { std::vector<clap_event_note_t> notes; std::vector<clap_event_param_value_t> params; std::vector<const clap_event_header_t*> all; };
static uint32_t evSize(const clap_input_events_t* l) { return uint32_t(static_cast<Events*>(l->ctx)->all.size()); }
static const clap_event_header_t* evGet(const clap_input_events_t* l, uint32_t i) { return static_cast<Events*>(l->ctx)->all[i]; }
struct Mem { std::vector<char> d; size_t r = 0; };
static int64_t memWrite(const clap_ostream_t* s, const void* b, uint64_t n) { auto* m = (Mem*)s->ctx; m->d.insert(m->d.end(), (const char*)b, (const char*)b + n); return int64_t(n); }
static int64_t memRead(const clap_istream_t* s, void* b, uint64_t n) { auto* m = (Mem*)s->ctx; n = std::min<uint64_t>(n, m->d.size() - m->r); memcpy(b, m->d.data() + m->r, n); m->r += n; return int64_t(n); }

static std::vector<float> render(const clap_plugin_t* p, int prog, int frames, int setId = -1, double setVal = 0) {
  std::vector<float> out(frames * 2);
  std::vector<float> L(512), R(512);
  for (int pos = 0; pos < frames; pos += 512) {
    Events ev;
    ev.notes.reserve(8); ev.params.reserve(2);
    auto note = [&](int t, bool on, int key, double vel) {
      clap_event_note_t e{}; e.header = {sizeof e, uint32_t(t), CLAP_CORE_EVENT_SPACE_ID, uint16_t(on ? CLAP_EVENT_NOTE_ON : CLAP_EVENT_NOTE_OFF), 0};
      e.note_id = -1; e.port_index = 0; e.channel = 0; e.key = int16_t(key); e.velocity = vel; ev.notes.push_back(e);
    };
    if (pos == 0 && prog >= 0) {
      clap_event_param_value_t e{}; e.header = {sizeof e, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0};
      e.param_id = 0; e.note_id = -1; e.port_index = -1; e.channel = -1; e.key = -1; e.value = prog; ev.params.push_back(e);
    }
    if (pos == 0 && setId >= 0) {
      clap_event_param_value_t e{}; e.header = {sizeof e, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0};
      e.param_id = clap_id(setId); e.note_id = -1; e.port_index = -1; e.channel = -1; e.key = -1; e.value = setVal; ev.params.push_back(e);
    }
    const int on1 = 0, on2 = 22050, off = 66150;
    for (int t : {on1, on2}) if (t >= pos && t < pos + 512) note(t - pos, true, t ? 55 : 48, 0.8);
    if (off >= pos && off < pos + 512) { note(off - pos, false, 48, 0); note(off - pos, false, 55, 0); }
    for (auto& e : ev.params) ev.all.push_back(&e.header);
    for (auto& e : ev.notes) ev.all.push_back(&e.header);
    clap_input_events_t in{&ev, evSize, evGet};
    clap_output_events_t outEv{nullptr, [](const clap_output_events_t*, const clap_event_header_t*) { return true; }};
    float* ch[2] = {L.data(), R.data()};
    clap_audio_buffer_t ob{}; ob.data32 = ch; ob.channel_count = 2;
    clap_process_t pr{}; pr.frames_count = uint32_t(std::min(512, frames - pos)); pr.audio_outputs = &ob; pr.audio_outputs_count = 1;
    pr.in_events = &in; pr.out_events = &outEv; pr.steady_time = pos;
    if (p->process(p, &pr) != CLAP_PROCESS_CONTINUE) { fprintf(stderr, "process failed\n"); break; }
    for (uint32_t i = 0; i < pr.frames_count; i++) { out[2 * (pos + i)] = L[i]; out[2 * (pos + i) + 1] = R[i]; }
  }
  return out;
}

int main(int argc, char** argv) {
  if (argc < 3) { fprintf(stderr, "usage: clap_host_test PLUGIN.clap OUT.wav\n"); return 2; }
  void* h = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
  if (!h) { fprintf(stderr, "dlopen: %s\n", dlerror()); return 1; }
  auto* entry = (const clap_plugin_entry_t*)dlsym(h, "clap_entry");
  if (!entry || !entry->init(argv[1])) { fprintf(stderr, "no entry\n"); return 1; }
  auto* fac = (const clap_plugin_factory_t*)entry->get_factory(CLAP_PLUGIN_FACTORY_ID);
  const clap_plugin_descriptor_t* d = fac->get_plugin_descriptor(fac, 0);
  printf("plugin: %s (%s) %s\n", d->name, d->id, d->version);
  auto make = [&]() { const clap_plugin_t* p = fac->create_plugin(fac, &kHost, d->id); p->init(p); p->activate(p, 44100, 32, 512); p->start_processing(p); return p; };
  const clap_plugin_t* p = make();
  auto* params = (const clap_plugin_params_t*)p->get_extension(p, CLAP_EXT_PARAMS);
  clap_param_info_t pi; params->get_info(p, 0, &pi);
  char txt[128]; params->value_to_text(p, 0, 7, txt, sizeof txt);
  printf("param 0: %s %g..%g, value 7 = \"%s\"\n", pi.name, pi.min_value, pi.max_value, txt);
  printf("%u params\n", params->count(p));
  for (uint32_t i : {1u, 2u, 22u, 108u, 342u}) {
    params->get_info(p, i, &pi); double v; params->get_value(p, pi.id, &v);
    char t0[128], t1[128]; params->value_to_text(p, pi.id, v, t0, sizeof t0); params->value_to_text(p, pi.id, 0.25, t1, sizeof t1);
    printf("  id %u \"%s\" default %.4g, value %.4g = \"%s\", at 0.25 = \"%s\"\n", pi.id, pi.name, pi.default_value, v, t0, t1);
  }
  const int frames = 44100 * 2;
  auto rmsOf = [](const std::vector<float>& x) { double r = 0; for (float s : x) r += s * s; return std::sqrt(r / x.size()); };
  const clap_plugin_t* p0 = make();
  const double r0 = rmsOf(render(p0, 7, frames));
  { double v; params->get_value(p0, 108, &v); char t[128]; params->value_to_text(p0, 108, v, t, sizeof t);
    printf("program 7 render rms %.4f (its Output gain %s)\n", r0, t); }
  auto a = render(p, 7, frames, 108, 0.5);   // param 107 "Output gain" (id 108) to -15 dB
  double gv; params->get_value(p, 108, &gv); char gt[128]; params->value_to_text(p, 108, gv, gt, sizeof gt);
  printf("program 7 with Output gain set to 0.5 (\"%s\", reads back %.6g): rms %.4f\n", gt, gv, rmsOf(a));
  auto* st = (const clap_plugin_state_t*)p->get_extension(p, CLAP_EXT_STATE);
  Mem m; clap_ostream_t os{&m, memWrite};
  const bool saved = st->save(p, &os);
  printf("state save: %s, %zu bytes\n", saved ? "ok" : "FAILED", m.d.size());
  const clap_plugin_t* q = make();
  clap_istream_t is{&m, memRead};
  printf("state load: %s\n", ((const clap_plugin_state_t*)q->get_extension(q, CLAP_EXT_STATE))->load(q, &is) ? "ok" : "FAILED");
  double v; params->get_value(q, 0, &v); printf("restored program %g\n", v);
  params->get_value(q, 108, &v); printf("restored Output gain %.6g\n", v);
  auto b = render(q, -1, frames);
  double diff = 0; for (size_t i = 0; i < a.size(); i++) diff = std::max(diff, double(std::fabs(a[i] - b[i])));
  printf("second instance after state load: max diff %.3g (rand stream differs per instance: small differences expected only if the preset uses randomness)\n", diff);
  FILE* o = fopen(argv[2], "wb"); uint32_t n = uint32_t(a.size() * 4), sr = 44100, br = sr * 8; uint16_t f3 = 3, c2 = 2, ba = 8, bits = 32;
  uint32_t v16 = 16, riff = 36 + n;
  fwrite("RIFF", 1, 4, o); fwrite(&riff, 4, 1, o); fwrite("WAVEfmt ", 1, 8, o); fwrite(&v16, 4, 1, o); fwrite(&f3, 2, 1, o); fwrite(&c2, 2, 1, o);
  fwrite(&sr, 4, 1, o); fwrite(&br, 4, 1, o); fwrite(&ba, 2, 1, o); fwrite(&bits, 2, 1, o); fwrite("data", 1, 4, o); fwrite(&n, 4, 1, o);
  fwrite(a.data(), 4, a.size(), o); fclose(o);
  for (auto* x : {p, q, p0}) { x->stop_processing(x); x->deactivate(x); x->destroy(x); }
  entry->deinit();
  return 0;
}
