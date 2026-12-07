// Oatmeal rebuild — minimal CLAP instrument around oatmeal::Synth (phase 8, milestone M3: playable, generic UI).
// Stereo out, one note port (CLAP notes or raw MIDI), parameters: Program (id 0, 0-63) and the original's 342
// parameters (id 1 + index, normalised 0..1 as in the VST 2 original, with its display text); host state = the
// original's v38 bank chunk + current program. The factory bank (oatmealprs.dat next to the .clap file, or $OATMEAL_BANK, which may be
// any .omb/.fxb/... file) is loaded at start-up.
#include <clap/clap.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dlfcn.h>
#include <sys/stat.h>
#endif
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cctype>
#include <cstring>
#include <mutex>
#include <string>
#include "synth.h"
#include "../gui/editor.h"
#include "../gui/window.h"
#include "../gui/dialog.h"
#include "preset.h"
#include "random_patch.h"
#include "x87.h"
#include <chrono>
#include <array>
#include <fstream>
#include <memory>
#include <vector>

using namespace oatmeal;

namespace {

const char* kFeatures[] = {CLAP_PLUGIN_FEATURE_INSTRUMENT, CLAP_PLUGIN_FEATURE_SYNTHESIZER, CLAP_PLUGIN_FEATURE_STEREO, nullptr};
const clap_plugin_descriptor_t kDesc = {
    CLAP_VERSION_INIT, "org.oatmeal-rebuild.oatmeal", "Oatmeal64", "Fuzzpilz",
    "", "", "", "1.0.0", "Oatmeal64 by Fuzzpilz: the Oatmeal synthesizer as a native 64-bit plugin", kFeatures};
constexpr clap_id kParamProgram = 0;
constexpr uint32_t kStateMagic = 0x4f617443;   // "OatC"

#if defined(_WIN32)
constexpr const char* kWindowApi = CLAP_WINDOW_API_WIN32;
#elif defined(__APPLE__)
constexpr const char* kWindowApi = CLAP_WINDOW_API_COCOA;
#else
constexpr const char* kWindowApi = CLAP_WINDOW_API_X11;
#endif

size_t lastSlash(const std::string& p) {
#ifdef _WIN32
  return p.find_last_of("/\\");
#else
  return p.rfind('/');
#endif
}
bool isAbsolute(const std::string& p) {
#ifdef _WIN32
  return (p.size() > 1 && p[1] == ':') || (!p.empty() && (p[0] == '/' || p[0] == '\\'));
#else
  return !p.empty() && p[0] == '/';
#endif
}

std::string pluginDir() {   // the folder of this module (UTF-8)
#ifdef _WIN32
  HMODULE m = nullptr;
  if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                          reinterpret_cast<LPCWSTR>(&pluginDir), &m)) return "";
  wchar_t w[32768];
  const DWORD n = GetModuleFileNameW(m, w, DWORD(sizeof w / sizeof w[0]));
  if (!n || n >= sizeof w / sizeof w[0]) return "";
  std::string p(size_t(WideCharToMultiByte(CP_UTF8, 0, w, int(n), nullptr, 0, nullptr, nullptr)), '\0');
  WideCharToMultiByte(CP_UTF8, 0, w, int(n), p.data(), int(p.size()), nullptr, nullptr);
#else
  Dl_info info{};
  if (!dladdr(reinterpret_cast<void*>(&pluginDir), &info) || !info.dli_fname) return "";
  std::string p = info.dli_fname;
#endif
  const auto s = lastSlash(p);
  return s == std::string::npos ? "" : p.substr(0, s);
}

bool exists(const std::string& path) {
  if (FILE* f = openFile(path, "rb")) { std::fclose(f); return true; }
  return false;
}

// Bank and skins: next to the module (CLAP, or the original pack layout), else in a VST3 bundle's Contents/Resources
// (the module is Oatmeal.vst3/Contents/<arch>-<os>/Oatmeal.{vst3,so}, or on macOS <bundle>/Contents/MacOS/Oatmeal).
std::string resourceDir() {
  static const std::string dir = [] {
    const std::string here = pluginDir(), res = here + "/../Resources";
    for (const std::string& d : {here, res})
      if (exists(d + "/oatmealprs.dat") || exists(d + "/oatmeal skins/default.oms")) return d;
    return here;
  }();
  return dir;
}

// Per-user settings folder (always writable, unlike Program Files): %APPDATA%\Oatmeal, ~/Library/Application
// Support/Oatmeal, $XDG_CONFIG_HOME/oatmeal or ~/.config/oatmeal. Created on demand; "" if there is none.
std::string configDir(bool create) {
  std::string d;
#ifdef _WIN32
  if (const wchar_t* a = _wgetenv(L"APPDATA")) {
    const std::wstring w = std::wstring(a) + L"\\Oatmeal";
    if (create) CreateDirectoryW(w.c_str(), nullptr);
    d.resize(size_t(WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), nullptr, 0, nullptr, nullptr)));
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), d.data(), int(d.size()), nullptr, nullptr);
  }
#elif defined(__APPLE__)
  if (const char* h = std::getenv("HOME")) d = std::string(h) + "/Library/Application Support/Oatmeal";
  if (create && !d.empty()) mkdir(d.c_str(), 0755);
#else
  if (const char* x = std::getenv("XDG_CONFIG_HOME"); x && *x) d = std::string(x) + "/oatmeal";
  else if (const char* h = std::getenv("HOME")) d = std::string(h) + "/.config/oatmeal";
  if (create && !d.empty()) { mkdir(d.substr(0, d.rfind('/')).c_str(), 0755); mkdir(d.c_str(), 0755); }
#endif
  return d;
}

struct Plugin {
  clap_plugin_t plugin;
  const clap_host_t* host;
  Synth synth;
  std::mutex lock;                     // held by process(); state loads take it too
  std::atomic<int> pendingProgram{-1};
  std::atomic<bool> rescan{false};     // program / state changed: host should re-read all values
  const clap_host_params_t* hostParams = nullptr;

  // GUI (main thread). Edits go to the audio thread through `queue` (process() / flush apply them to the synth and
  // report them to the host as output events); `shadow` shows a value until the audio thread has applied it.
  struct GuiEvent { enum Type { Begin, Value, End, Special, Table } type; int index; float value; std::vector<float> data = {}; };
  std::mutex queueLock;
  std::vector<GuiEvent> queue;
  std::array<std::atomic<float>, kNumParams> shadow{};
  std::array<std::atomic<int>, kNumParams> shadowPending{};
  std::unique_ptr<gui::Skin> skin;
  std::unique_ptr<gui::EditorModel> model;
  std::unique_ptr<gui::Editor> editor;
  std::unique_ptr<gui::NativeWindow> window;
  const clap_host_timer_support_t* hostTimer = nullptr;
  clap_id timer = CLAP_INVALID_ID;
  const clap_host_state_t* hostState = nullptr;
  gui::Dialog dialog;                  // file / question / message dialog in progress (main thread)
  int dialogAction = -1;
  std::atomic<int> sampleRate{44100};
  std::string lastDir, message;
  std::chrono::steady_clock::time_point messageUntil;
  void say(const std::string& m) { message = m; messageUntil = std::chrono::steady_clock::now() + std::chrono::seconds(4); }
  void push(GuiEvent e) {
    { std::lock_guard<std::mutex> g(queueLock); queue.push_back(std::move(e)); }
    if (hostParams) hostParams->request_flush(host);
  }
};

Plugin* self(const clap_plugin_t* p) { return static_cast<Plugin*>(p->plugin_data); }

// --- note ports ---
uint32_t notePortsCount(const clap_plugin_t*, bool isInput) { return isInput ? 1 : 0; }
bool notePortsGet(const clap_plugin_t*, uint32_t index, bool isInput, clap_note_port_info_t* info) {
  if (!isInput || index != 0) return false;
  info->id = 0;
  info->supported_dialects = CLAP_NOTE_DIALECT_CLAP | CLAP_NOTE_DIALECT_MIDI;
  info->preferred_dialect = CLAP_NOTE_DIALECT_MIDI;
  std::snprintf(info->name, sizeof info->name, "MIDI in");
  return true;
}
const clap_plugin_note_ports_t kNotePorts = {notePortsCount, notePortsGet};

// --- audio ports ---
uint32_t audioPortsCount(const clap_plugin_t*, bool isInput) { return isInput ? 0 : 1; }
bool audioPortsGet(const clap_plugin_t*, uint32_t index, bool isInput, clap_audio_port_info_t* info) {
  if (isInput || index != 0) return false;
  info->id = 0;
  std::snprintf(info->name, sizeof info->name, "Output");
  info->channel_count = 2;
  info->flags = CLAP_AUDIO_PORT_IS_MAIN;
  info->port_type = CLAP_PORT_STEREO;
  info->in_place_pair = CLAP_INVALID_ID;
  return true;
}
const clap_plugin_audio_ports_t kAudioPorts = {audioPortsCount, audioPortsGet};

// --- GUI edits -> synth + host (audio thread, or main thread in flush when not processing) ---
void drainGui(Plugin* pl, const clap_output_events_t* out) {
  std::vector<Plugin::GuiEvent> evs;
  {
    std::unique_lock<std::mutex> g(pl->queueLock, std::try_to_lock);
    if (!g.owns_lock() || pl->queue.empty()) return;
    evs.swap(pl->queue);
  }
  Synth& s = pl->synth;
  for (const auto& e : evs) {
    if (e.type == Plugin::GuiEvent::Special) {
      const int before = s.program();
      switch (e.index) {
        case gui::kPrevPatch: s.setProgram((before + 63) % 64); break;
        case gui::kNextPatch: s.setProgram((before + 1) % 64); break;
        case gui::kResetPatch: s.resetProgram(); pl->rescan = true; break;
        case gui::kPanic: s.allNotesOff(); break;
        default: break;
      }
      if (s.program() != before) {
        pl->rescan = true;
        if (out) {
          clap_event_param_value_t v{};
          v.header = {sizeof v, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0};
          v.param_id = kParamProgram; v.note_id = -1; v.port_index = -1; v.channel = -1; v.key = -1; v.value = s.program();
          out->try_push(out, &v.header);
        }
      }
      continue;
    }
    if (e.type == Plugin::GuiEvent::Table) { s.setTable(e.index, e.data.data(), int(e.data.size())); continue; }
    if (e.type == Plugin::GuiEvent::Value) {
      s.setParameter(e.index, e.value);
      pl->shadowPending[e.index]--;
    }
    if (!out) continue;
    if (e.type == Plugin::GuiEvent::Value) {
      clap_event_param_value_t v{};
      v.header = {sizeof v, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0};
      v.param_id = clap_id(e.index + 1); v.note_id = -1; v.port_index = -1; v.channel = -1; v.key = -1; v.value = e.value;
      out->try_push(out, &v.header);
    } else {
      clap_event_param_gesture_t gst{};
      gst.header = {sizeof gst, 0, CLAP_CORE_EVENT_SPACE_ID,
                    uint16_t(e.type == Plugin::GuiEvent::Begin ? CLAP_EVENT_PARAM_GESTURE_BEGIN : CLAP_EVENT_PARAM_GESTURE_END), 0};
      gst.param_id = clap_id(e.index + 1);
      out->try_push(out, &gst.header);
    }
  }
  if (pl->rescan) pl->host->request_callback(pl->host);
}

// --- params ---
uint32_t paramsCount(const clap_plugin_t*) { return 1 + kNumParams; }
bool paramsInfo(const clap_plugin_t*, uint32_t index, clap_param_info_t* info) {
  if (index > uint32_t(kNumParams)) return false;
  std::memset(info, 0, sizeof *info);
  if (index == 0) {
    info->id = kParamProgram;
    info->flags = CLAP_PARAM_IS_STEPPED | CLAP_PARAM_IS_AUTOMATABLE;
    std::snprintf(info->name, sizeof info->name, "Program");
    info->min_value = 0; info->max_value = 63; info->default_value = 0;
    return true;
  }
  static const ProgramRecord init = ProgramRecord::init(0);
  const int i = int(index) - 1;
  info->id = clap_id(index);
  info->flags = CLAP_PARAM_IS_AUTOMATABLE;
  std::snprintf(info->name, sizeof info->name, "%s", paramName(i));
  info->min_value = 0; info->max_value = 1;
  info->default_value = getParameter(init.data(), i);
  return true;
}
bool paramsValue(const clap_plugin_t* p, clap_id id, double* v) {
  X87Extended fpu;   // (x87.h)
  if (id == kParamProgram) {
    const int pend = self(p)->pendingProgram.load();
    *v = pend >= 0 ? pend : self(p)->synth.program();
    return true;
  }
  if (id > uint32_t(kNumParams)) return false;
  *v = self(p)->synth.getParameter(int(id) - 1);
  return true;
}
bool paramsToText(const clap_plugin_t* p, clap_id id, double v, char* out, uint32_t size) {
  X87Extended fpu;   // (x87.h)
  if (id == kParamProgram) {
    const int i = int(v + 0.5);
    if (i < 0 || i > 63) return false;
    std::snprintf(out, size, "%d: %s", i, self(p)->synth.bank()[i].name().c_str());
    return true;
  }
  if (id > uint32_t(kNumParams)) return false;
  std::snprintf(out, size, "%s", self(p)->synth.paramText(int(id) - 1, float(v)).c_str());
  return true;
}
bool paramsFromText(const clap_plugin_t*, clap_id id, const char* text, double* v) {
  if (id == kParamProgram) { *v = std::atoi(text); return true; }
  return false;
}
void applyEvent(Plugin* pl, const clap_event_header_t* h);
void paramsFlush(const clap_plugin_t* p, const clap_input_events_t* in, const clap_output_events_t* out) {
  X87Extended fpu;   // (x87.h)
  Plugin* pl = self(p);
  std::lock_guard<std::mutex> g(pl->lock);
  for (uint32_t i = 0, n = in->size(in); i < n; i++) applyEvent(pl, in->get(in, i));
  drainGui(pl, out);
}
const clap_plugin_params_t kParams = {paramsCount, paramsInfo, paramsValue, paramsToText, paramsFromText, paramsFlush};

// --- state: "OatC", program index, bank chunk (v38, readable by the original) ---
bool writeAll(const clap_ostream_t* s, const void* d, size_t n) {
  const char* c = static_cast<const char*>(d);
  while (n) { const int64_t k = s->write(s, c, n); if (k <= 0) return false; c += k; n -= size_t(k); }
  return true;
}
bool stateSave(const clap_plugin_t* p, const clap_ostream_t* s) {
  X87Extended fpu;   // (x87.h)
  Plugin* pl = self(p);
  std::lock_guard<std::mutex> g(pl->lock);
  const auto bank = pl->synth.saveBank();
  const uint32_t hdr[2] = {kStateMagic, uint32_t(pl->synth.program())};
  return writeAll(s, hdr, sizeof hdr) && writeAll(s, bank.data(), bank.size());
}
bool stateLoad(const clap_plugin_t* p, const clap_istream_t* s) {
  X87Extended fpu;   // (x87.h)
  std::vector<uint8_t> d;
  uint8_t buf[65536];
  for (int64_t k; (k = s->read(s, buf, sizeof buf)) > 0;) d.insert(d.end(), buf, buf + k);
  if (d.size() < 8) return false;
  uint32_t hdr[2];
  std::memcpy(hdr, d.data(), 8);
  if (hdr[0] != kStateMagic) return false;
  Plugin* pl = self(p);
  std::lock_guard<std::mutex> g(pl->lock);
  pl->synth.allNotesOff();
  if (pl->synth.loadChunk(d.data() + 8, d.size() - 8) != LoadResult::Ok) return false;
  pl->synth.setProgram(int(hdr[1] & 63));
  if (pl->hostParams) pl->hostParams->rescan(pl->host, CLAP_PARAM_RESCAN_VALUES | CLAP_PARAM_RESCAN_TEXT);   // main thread
  return true;
}
const clap_plugin_state_t kState = {stateSave, stateLoad};

// --- plugin ---
void applyEvent(Plugin* pl, const clap_event_header_t* h) {
  if (h->space_id != CLAP_CORE_EVENT_SPACE_ID) return;
  Synth& s = pl->synth;
  const int t = int(h->time);
  switch (h->type) {
    case CLAP_EVENT_NOTE_ON: case CLAP_EVENT_NOTE_OFF: {
      const auto* e = reinterpret_cast<const clap_event_note_t*>(h);
      if (e->key < 0 || e->key > 127) break;
      const int ch = e->channel < 0 ? 0 : e->channel & 15;
      int vel = int(e->velocity * 127.0 + 0.5);
      if (h->type == CLAP_EVENT_NOTE_ON && vel < 1) vel = 1;
      s.midi(t, uint8_t((h->type == CLAP_EVENT_NOTE_ON ? 0x90 : 0x80) | ch), uint8_t(e->key),
             uint8_t(h->type == CLAP_EVENT_NOTE_ON ? vel : 0));
      break;
    }
    case CLAP_EVENT_MIDI: {
      const auto* e = reinterpret_cast<const clap_event_midi_t*>(h);
      s.midi(t, e->data[0], e->data[1], e->data[2]);
      break;
    }
    case CLAP_EVENT_PARAM_VALUE: {
      const auto* e = reinterpret_cast<const clap_event_param_value_t*>(h);
      if (e->param_id == kParamProgram) {
        const int before = s.program();
        // a program change suspends (notes off) like the original: only on a new value, as hosts repeat automation
        if (int(e->value + 0.5) != before) s.setProgram(int(e->value + 0.5));
        pl->pendingProgram = -1;
        if (s.program() != before) { pl->rescan = true; pl->host->request_callback(pl->host); }
      } else if (e->param_id <= uint32_t(kNumParams)) {
        s.setParameter(int(e->param_id) - 1, float(e->value));
      }
      break;
    }
    default: break;
  }
}

bool init(const clap_plugin_t* p) {
  X87Extended fpu;   // (x87.h)
  Plugin* pl = self(p);
  std::string path;
  if (const char* env = std::getenv("OATMEAL_BANK")) path = env;
  else path = resourceDir() + "/oatmealprs.dat";
  const auto d = readFile(path);
  if (!d.empty()) pl->synth.loadChunk(d.data(), d.size());
  pl->hostParams = static_cast<const clap_host_params_t*>(pl->host->get_extension(pl->host, CLAP_EXT_PARAMS));
  pl->hostState = static_cast<const clap_host_state_t*>(pl->host->get_extension(pl->host, CLAP_EXT_STATE));
  pl->hostTimer = static_cast<const clap_host_timer_support_t*>(pl->host->get_extension(pl->host, CLAP_EXT_TIMER_SUPPORT));
  return true;
}
void guiDestroy(const clap_plugin_t* p);
void destroy(const clap_plugin_t* p) { guiDestroy(p); delete self(p); }
bool activate(const clap_plugin_t* p, double sr, uint32_t, uint32_t) {
  X87Extended fpu;   // (x87.h)
  Plugin* pl = self(p);
  std::lock_guard<std::mutex> g(pl->lock);
  pl->synth.setSampleRate(int(sr + 0.5));
  pl->sampleRate = int(sr + 0.5);
  return true;
}
void deactivate(const clap_plugin_t*) {}
bool startProcessing(const clap_plugin_t*) { return true; }
void stopProcessing(const clap_plugin_t*) {}
void reset(const clap_plugin_t* p) { X87Extended fpu; Plugin* pl = self(p); std::lock_guard<std::mutex> g(pl->lock); pl->synth.allNotesOff(); }

clap_process_status process(const clap_plugin_t* p, const clap_process_t* pr) {
  X87Extended fpu;   // (x87.h)
  Plugin* pl = self(p);
  const uint32_t n = pr->frames_count;
  if (pr->audio_outputs_count < 1 || pr->audio_outputs[0].channel_count < 2) return CLAP_PROCESS_ERROR;
  float* L = pr->audio_outputs[0].data32[0];
  float* R = pr->audio_outputs[0].data32[1];
  std::unique_lock<std::mutex> g(pl->lock, std::try_to_lock);
  if (!g.owns_lock()) {   // a state load is in progress
    std::memset(L, 0, n * sizeof(float)); std::memset(R, 0, n * sizeof(float));
    return CLAP_PROCESS_CONTINUE;
  }
  if (pr->transport && (pr->transport->flags & CLAP_TRANSPORT_HAS_TEMPO)) pl->synth.setTempo(pr->transport->tempo);
  for (uint32_t i = 0, k = pr->in_events->size(pr->in_events); i < k; i++) applyEvent(pl, pr->in_events->get(pr->in_events, i));
  drainGui(pl, pr->out_events);
  pl->synth.process(L, R, int(n));
  return CLAP_PROCESS_CONTINUE;
}

// --- GUI (X11, skin from $OATMEAL_SKIN, else "oatmeal skins/current" next to the plugin, else default.oms) ---
struct GuiModel : gui::EditorModel {
  Plugin* pl;
  explicit GuiModel(Plugin* p) : pl(p) {}
  const uint8_t* programData() const override { return pl->synth.patch().data(); }
  float param(int i) const override {
    return pl->shadowPending[i].load() > 0 ? pl->shadow[i].load() : pl->synth.getParameter(i);
  }
  std::string paramText(int i, float v) const override { return pl->synth.paramText(i, v); }
  void beginEdit(int i) override { pl->push({Plugin::GuiEvent::Begin, i, 0}); }
  void setParam(int i, float v) override {
    pl->shadow[i] = v; pl->shadowPending[i]++;
    pl->push({Plugin::GuiEvent::Value, i, v});
  }
  void endEdit(int i) override { pl->push({Plugin::GuiEvent::End, i, 0}); }
  int program() const override { return pl->synth.program(); }
  std::string programName(int i) const override { return pl->synth.bank()[i & 63].name(); }
  void special(int a) override;
  std::string message() const override {
    return std::chrono::steady_clock::now() < pl->messageUntil ? pl->message : std::string();
  }
  void setTable(int off, const float* v, int n) override {
    pl->push({Plugin::GuiEvent::Table, off, 0, std::vector<float>(v, v + n)});
    if (pl->hostState) pl->hostState->mark_dirty(pl->host);
  }
  int generation() const override { return pl->synth.generation(); }
};

std::string readTextFile(const std::string& path) {
  const auto d = readFile(path);
  std::string s(d.begin(), d.end());
  if (const auto nl = s.find('\n'); nl != std::string::npos) s.resize(nl);
  while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' ')) s.pop_back();
  return s;
}

bool guiIsApiSupported(const clap_plugin_t*, const char* api, bool floating) {
  return !floating && !std::strcmp(api, kWindowApi);
}
bool guiGetPreferredApi(const clap_plugin_t*, const char** api, bool* floating) {
  *api = kWindowApi; *floating = false; return true;
}
bool guiCreate(const clap_plugin_t* p, const char* api, bool floating) {
  X87Extended fpu;   // (x87.h)
  if (!guiIsApiSupported(p, api, floating)) return false;
  Plugin* pl = self(p);
  {   // (re)load every time the editor opens: a skin chosen with the skin button applies from the next opening
    auto skin = std::make_unique<gui::Skin>();
    std::vector<std::string> tries;
    if (const char* env = std::getenv("OATMEAL_SKIN")) tries.push_back(env);
    const std::string dir = resourceDir() + "/oatmeal skins/";
    std::string cur = readTextFile(configDir(false) + "/skin");   // the skin button's choice
    if (cur.empty()) cur = readTextFile(dir + "current");          // else the original pack's (its skin button)
#ifndef _WIN32
    for (auto& c : cur) if (c == '\\') c = '/';   // the original wrote Windows paths
#endif
    if (!cur.empty()) tries.push_back(isAbsolute(cur) ? cur : dir + cur);
    tries.push_back(dir + "default.oms");
    bool ok = false;
    for (auto& t : tries) { *skin = gui::Skin(); if (skin->load(t)) { ok = true; break; } }
    if (!ok) return false;
    pl->skin = std::move(skin);
  }
  pl->model = std::make_unique<GuiModel>(pl);
  pl->editor = std::make_unique<gui::Editor>(*pl->skin, *pl->model);
  pl->window = std::make_unique<gui::NativeWindow>(*pl->editor);
  return true;
}
void guiDestroy(const clap_plugin_t* p) {
  Plugin* pl = self(p);
  if (pl->hostTimer && pl->timer != CLAP_INVALID_ID) pl->hostTimer->unregister_timer(pl->host, pl->timer);
  pl->timer = CLAP_INVALID_ID;
  pl->window.reset(); pl->editor.reset(); pl->model.reset();
}
bool guiSetScale(const clap_plugin_t*, double) { return false; }
bool guiGetSize(const clap_plugin_t* p, uint32_t* w, uint32_t* h) {
  Plugin* pl = self(p);
  if (!pl->skin) return false;
  *w = uint32_t(pl->skin->w); *h = uint32_t(pl->skin->h);
  return true;
}
bool guiCanResize(const clap_plugin_t*) { return false; }
bool guiGetResizeHints(const clap_plugin_t*, clap_gui_resize_hints_t*) { return false; }
bool guiAdjustSize(const clap_plugin_t* p, uint32_t* w, uint32_t* h) { return guiGetSize(p, w, h); }
bool guiSetSize(const clap_plugin_t* p, uint32_t w, uint32_t h) {
  uint32_t a, b; return guiGetSize(p, &a, &b) && a == w && b == h;
}
bool guiSetParent(const clap_plugin_t* p, const clap_window_t* win) {
  Plugin* pl = self(p);
  #if defined(_WIN32)
  if (!pl->window || !pl->window->open(reinterpret_cast<uintptr_t>(win->win32))) return false;
#elif defined(__APPLE__)
  if (!pl->window || !pl->window->open(reinterpret_cast<uintptr_t>(win->cocoa))) return false;
#else
  if (!pl->window || !pl->window->open(uintptr_t(win->x11))) return false;
#endif
  if (pl->hostTimer && pl->timer == CLAP_INVALID_ID) pl->hostTimer->register_timer(pl->host, 30, &pl->timer);
  return true;
}
bool guiSetTransient(const clap_plugin_t*, const clap_window_t*) { return false; }
void guiSuggestTitle(const clap_plugin_t*, const char*) {}
bool guiShow(const clap_plugin_t* p) { if (self(p)->window) self(p)->window->show(true); return true; }
bool guiHide(const clap_plugin_t* p) { if (self(p)->window) self(p)->window->show(false); return true; }
const clap_plugin_gui_t kGui = {guiIsApiSupported, guiGetPreferredApi, guiCreate, guiDestroy, guiSetScale, guiGetSize,
                                guiCanResize, guiGetResizeHints, guiAdjustSize, guiSetSize, guiSetParent, guiSetTransient,
                                guiSuggestTitle, guiShow, guiHide};
const char* const kAbout =
    "Oatmeal, (c) 2005-8 Jakob Katz or something.\n\nRelease 38-1.\n\nOatmeal64: the original plugin rebuilt as native 64-bit code. "
    "Skin PNGs by libpng. CLAP plugin; VST3 via clap-wrapper.";

void GuiModel::special(int a) {
  Plugin* p = pl;
  if (p->dialog.busy()) { p->say("Close the open dialog first"); return; }
  const std::vector<gui::Dialog::Filter> patch = {{"Oatmeal patch", "*.omp *.fxp"}, {"All Files", "*"}},
                                         bank = {{"Oatmeal bank", "*.omb *.fxb"}, {"All Files", "*"}},
                                         skin = {{"Oatmeal skin", "*.oms"}, {"All Files", "*"}};
  const std::string dir = p->lastDir.empty() ? resourceDir() : p->lastDir;
  bool started = true;
  switch (a) {
    case gui::kAbout: started = p->dialog.message("About Oatmeal", kAbout); break;
    case gui::kSavePatch: started = p->dialog.saveFile("Save Patch", patch, dir); break;
    case gui::kLoadPatch: started = p->dialog.openFile("Load patch", patch, dir); break;
    case gui::kSaveBank: started = p->dialog.saveFile("Save Bank", bank, dir); break;
    case gui::kLoadBank: started = p->dialog.openFile("Load bank", bank, dir); break;
    case gui::kSelectSkin: started = p->dialog.openFile("Select skin", skin, resourceDir() + "/oatmeal skins"); break;
    case gui::kResetPatch:
      started = p->dialog.question("Oatmeal", "Are you sure you want to reset this patch to the default settings?");
      break;
    case gui::kRandomPatch: {   // the original's generator (bit-exact port), into the current slot like a loaded patch
      Synth& syn = p->synth;
      const ProgramRecord r = randomPatch(syn.program(), p->sampleRate,
                                          [](const char* q) { return gui::Dialog::askNow("Oatmeal", q); });
      const std::vector<uint8_t> d = saveProgramChunk(r);
      LoadResult res;
      { std::lock_guard<std::mutex> g(p->lock); res = syn.loadChunk(d.data(), d.size()); }
      if (res != LoadResult::Ok) { p->say(std::string("Random patch failed: ") + toString(res)); return; }
      p->rescan = true; p->host->request_callback(p->host);
      if (p->hostState) p->hostState->mark_dirty(p->host);
      return;
    }
    default: p->push({Plugin::GuiEvent::Special, a, 0}); return;
  }
  if (started) p->dialogAction = a;
  else if (a == gui::kResetPatch) p->push({Plugin::GuiEvent::Special, a, 0});
  else p->say("No dialog program found (install zenity or kdialog)");   // (Linux only)
}

std::string lower(std::string s) { for (auto& c : s) c = char(std::tolower((unsigned char)c)); return s; }
bool endsWith(const std::string& s, const char* e) { const size_t n = std::strlen(e); return s.size() >= n && lower(s.substr(s.size() - n)) == e; }

void dialogDone(Plugin* pl, int action, const std::string& path) {
  const size_t slash = lastSlash(path);
  if (action != gui::kSelectSkin && slash != std::string::npos) pl->lastDir = path.substr(0, slash);
  Synth& s = pl->synth;
  switch (action) {
    case gui::kResetPatch: pl->push({Plugin::GuiEvent::Special, action, 0}); break;
    case gui::kLoadPatch: case gui::kLoadBank: {
      const auto d = readFile(path);
      LoadResult r = LoadResult::TooShort;
      if (!d.empty()) { std::lock_guard<std::mutex> g(pl->lock); r = s.loadChunk(d.data(), d.size()); }
      if (d.empty()) { pl->say("Error opening file!"); break; }
      if (r != LoadResult::Ok) { pl->say(std::string("Error opening preset: ") + toString(r)); break; }
      pl->rescan = true; pl->host->request_callback(pl->host);
      if (pl->hostState) pl->hostState->mark_dirty(pl->host);
      pl->say("Loaded " + path.substr(slash + 1));
      break;
    }
    case gui::kSavePatch: case gui::kSaveBank: {
      const bool bankFile = action == gui::kSaveBank;
      std::string f = path;
      if (!endsWith(f, bankFile ? ".omb" : ".omp") && !endsWith(f, bankFile ? ".fxb" : ".fxp")) f += bankFile ? ".omb" : ".omp";
      std::vector<uint8_t> d;
      {
        std::lock_guard<std::mutex> g(pl->lock);
        if (bankFile) d = endsWith(f, ".fxb") ? saveFxb(s.bank(), s.program()) : s.saveBank();
        else d = endsWith(f, ".fxp") ? saveFxp(s.bank()[s.program()]) : saveProgramChunk(s.bank()[s.program()]);
      }
      FILE* o = openFile(f, "wb");
      const bool ok = o && std::fwrite(d.data(), 1, d.size(), o) == d.size();
      if (o) std::fclose(o);
      pl->say(ok ? "Saved " + f.substr(lastSlash(f) + 1) : "Error writing to file!");
      break;
    }
    case gui::kSelectSkin: {
      const std::string dir = resourceDir() + "/oatmeal skins/";
      gui::Skin test;
      if (!test.load(path)) { pl->say("Skin error: " + test.error); break; }
      std::string rel = path, d = dir;
#ifdef _WIN32
      for (auto* x : {&rel, &d}) for (auto& c : *x) if (c == '/') c = '\\';   // the dialog gives backslashes
#endif
      if (rel.compare(0, d.size(), d) == 0) rel = rel.substr(d.size());
      FILE* o = openFile(configDir(true) + "/skin", "wb");   // per user: the plugin folder may be read-only
      if (!o) { pl->say("Failed to open config file!"); break; }
      std::fputs(rel.c_str(), o);
      std::fclose(o);
      pl->dialog.message("Oatmeal", "Skin selected. The change will take effect after closing all open Oatmeal editor windows.");
      pl->dialogAction = -1;
      return;
    }
    default: break;
  }
}

void onTimer(const clap_plugin_t* p, clap_id) {
  X87Extended fpu;   // (x87.h)
  Plugin* pl = self(p);
  bool ok; std::string res;
  if (pl->dialog.poll(ok, res)) {
    const int a = pl->dialogAction;
    pl->dialogAction = -1;
    if (ok && a >= 0) dialogDone(pl, a, res);
  }
  if (pl->window) pl->window->pump();
}
const clap_plugin_timer_support_t kTimer = {onTimer};

const void* getExtension(const clap_plugin_t*, const char* id) {
  if (!std::strcmp(id, CLAP_EXT_GUI)) return &kGui;
  if (!std::strcmp(id, CLAP_EXT_TIMER_SUPPORT)) return &kTimer;
  if (!std::strcmp(id, CLAP_EXT_NOTE_PORTS)) return &kNotePorts;
  if (!std::strcmp(id, CLAP_EXT_AUDIO_PORTS)) return &kAudioPorts;
  if (!std::strcmp(id, CLAP_EXT_PARAMS)) return &kParams;
  if (!std::strcmp(id, CLAP_EXT_STATE)) return &kState;
  return nullptr;
}
void onMainThread(const clap_plugin_t* p) {
  X87Extended fpu;   // (x87.h)
  Plugin* pl = self(p);
  if (pl->rescan.exchange(false) && pl->hostParams)
    pl->hostParams->rescan(pl->host, CLAP_PARAM_RESCAN_VALUES | CLAP_PARAM_RESCAN_TEXT);
}

const clap_plugin_t* create(const clap_host_t* host) {
  Plugin* pl = new Plugin();
  pl->host = host;
  pl->plugin = {&kDesc, pl, init, destroy, activate, deactivate, startProcessing, stopProcessing, reset, process,
                getExtension, onMainThread};
  return &pl->plugin;
}

// --- factory / entry ---
uint32_t factoryCount(const clap_plugin_factory_t*) { return 1; }
const clap_plugin_descriptor_t* factoryDesc(const clap_plugin_factory_t*, uint32_t i) { return i == 0 ? &kDesc : nullptr; }
const clap_plugin_t* factoryCreate(const clap_plugin_factory_t*, const clap_host_t* host, const char* id) {
  if (!clap_version_is_compatible(host->clap_version) || std::strcmp(id, kDesc.id)) return nullptr;
  return create(host);
}
const clap_plugin_factory_t kFactory = {factoryCount, factoryDesc, factoryCreate};

bool entryInit(const char*) { return true; }
void entryDeinit() {}
const void* entryFactory(const char* id) { return std::strcmp(id, CLAP_PLUGIN_FACTORY_ID) ? nullptr : &kFactory; }

}  // namespace

extern "C" CLAP_EXPORT const clap_plugin_entry_t clap_entry = {CLAP_VERSION_INIT, entryInit, entryDeinit, entryFactory};
