// clap_gui_test PLUGIN.clap OUT_PREFIX — opens the plugin GUI in an X11 parent window (run under xvfb-run; Windows
// build: a Win32 parent window, run under Wine), drives it
// with synthetic mouse events and checks the effects: knob drag -> parameter change + gesture/value output events,
// page button -> page switch. Screenshots: OUT_PREFIX-main.png, OUT_PREFIX-drag.png, OUT_PREFIX-midi.png.
#include <clap/clap.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#define strcasecmp _stricmp
static void* dlopen(const char* f, int) { return (void*)LoadLibraryA(f); }
static void* dlsym(void* h, const char* s) { return (void*)GetProcAddress((HMODULE)h, s); }
static void usleep(unsigned us) { Sleep(us / 1000); }
#define RTLD_NOW 0
#define RTLD_LOCAL 0
#elif defined(__APPLE__)
#include <strings.h>
#include <dlfcn.h>
#include <unistd.h>
#else
#include <strings.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <dlfcn.h>
#include <unistd.h>
#endif
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "../gui/image.h"
#include "../gui/skin.h"

static const clap_plugin_t* gPlugin;
static const void* hostGetExt(const clap_host_t*, const char*) { return nullptr; }
static void hostNop(const clap_host_t*) {}
static clap_host_t kHost = {CLAP_VERSION_INIT, nullptr, "gui-test", "", "", "1", hostGetExt, hostNop, hostNop, hostNop};

enum Ev { Press, Release, Motion };

#ifdef _WIN32
struct HostWindow {   // a top-level parent window; events go straight to the plugin's child window
  HWND parent = nullptr, child = nullptr;
  bool open(uint32_t w, uint32_t h) {
    WNDCLASSA wc{}; wc.lpfnWndProc = DefWindowProcA; wc.hInstance = GetModuleHandleA(nullptr); wc.lpszClassName = "OatTestHost";
    RegisterClassA(&wc);
    RECT r{0, 0, LONG(w), LONG(h)}; AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    parent = CreateWindowA("OatTestHost", "host", WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_CLIPCHILDREN, 0, 0, r.right - r.left,
                           r.bottom - r.top, nullptr, nullptr, wc.hInstance, nullptr);
    return parent != nullptr;
  }
  clap_window_t window() const { clap_window_t cw{}; cw.api = CLAP_WINDOW_API_WIN32; cw.win32 = parent; return cw; }
  bool findChild() { child = GetWindow(parent, GW_CHILD); return child != nullptr; }
  void sync() { for (MSG m; PeekMessageA(&m, nullptr, 0, 0, PM_REMOVE);) { TranslateMessage(&m); DispatchMessageA(&m); } }
  void send(Ev t, int x, int y, unsigned button, bool held) {
    const LPARAM lp = MAKELPARAM(x, y);
    const WPARAM mk = held ? MK_LBUTTON : 0;
    if (t == Motion) SendMessageA(child, WM_MOUSEMOVE, mk, lp);
    else if (button == 3) SendMessageA(child, t == Press ? WM_RBUTTONDOWN : WM_RBUTTONUP, mk, lp);
    else SendMessageA(child, t == Press ? WM_LBUTTONDOWN : WM_LBUTTONUP, mk, lp);
  }
  oatmeal::gui::Image grab(uint32_t w, uint32_t h) {
    oatmeal::gui::Image img{int(w), int(h)};
    HDC src = GetDC(child), mem = CreateCompatibleDC(src);
    BITMAPINFO bi{}; bi.bmiHeader = {sizeof bi.bmiHeader, LONG(w), -LONG(h), 1, 32, BI_RGB};
    void* bits = nullptr;
    HBITMAP bm = CreateDIBSection(src, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HGDIOBJ old = SelectObject(mem, bm);
    BitBlt(mem, 0, 0, int(w), int(h), src, 0, 0, SRCCOPY);
    GdiFlush();
    for (size_t i = 0; i < img.px.size(); i++) img.px[i] = static_cast<uint32_t*>(bits)[i] & 0xffffff;
    SelectObject(mem, old); DeleteObject(bm); DeleteDC(mem); ReleaseDC(child, src);
    return img;
  }
};
#elif defined(__APPLE__)
void* macOpen(uint32_t w, uint32_t h);   // clap_gui_host_cocoa.mm
void* macFirstChild(void* parent);
void macSync();
void macSend(void* child, int type, int x, int y, unsigned button, bool held);
bool macGrab(void* child, uint32_t w, uint32_t h, uint32_t* px);
struct HostWindow {
  void* parent = nullptr;
  void* child = nullptr;
  bool open(uint32_t w, uint32_t h) { return (parent = macOpen(w, h)) != nullptr; }
  clap_window_t window() const { clap_window_t cw{}; cw.api = CLAP_WINDOW_API_COCOA; cw.cocoa = parent; return cw; }
  bool findChild() { return (child = macFirstChild(parent)) != nullptr; }
  void sync() { macSync(); }
  void send(Ev t, int x, int y, unsigned button, bool held) { macSend(child, t == Press ? 0 : t == Release ? 1 : 2, x, y, button, held); }
  oatmeal::gui::Image grab(uint32_t w, uint32_t h) {
    oatmeal::gui::Image img{int(w), int(h)};
    macGrab(child, w, h, img.px.data());
    return img;
  }
};
#else
struct HostWindow {
  Display* dpy = nullptr;
  Window parent = 0, child = 0;
  bool open(uint32_t w, uint32_t h) {
    dpy = XOpenDisplay(nullptr);
    if (!dpy) return false;
    parent = XCreateSimpleWindow(dpy, DefaultRootWindow(dpy), 0, 0, w, h, 0, 0, 0);
    XMapWindow(dpy, parent); XSync(dpy, False);
    return true;
  }
  clap_window_t window() const { clap_window_t cw{}; cw.api = CLAP_WINDOW_API_X11; cw.x11 = parent; return cw; }
  bool findChild() {
    Window root, par, *kids = nullptr; unsigned nk = 0;
    XQueryTree(dpy, parent, &root, &par, &kids, &nk);
    if (nk >= 1) child = kids[0];
    if (kids) XFree(kids);
    return nk >= 1;
  }
  void sync() { XSync(dpy, False); }
  void send(Ev t, int x, int y, unsigned button, bool held) {
    XEvent e{};
    const unsigned state = held ? Button1Mask : 0;
    if (t == Motion) { e.xmotion.type = MotionNotify; e.xmotion.window = child; e.xmotion.x = x; e.xmotion.y = y; e.xmotion.state = state; }
    else { e.xbutton.type = t == Press ? ButtonPress : ButtonRelease; e.xbutton.window = child; e.xbutton.x = x; e.xbutton.y = y; e.xbutton.button = button; e.xbutton.state = state; }
    XSendEvent(dpy, child, False, 0, &e);
  }
  oatmeal::gui::Image grab(uint32_t w, uint32_t h) {
    XImage* im = XGetImage(dpy, parent, 0, 0, w, h, AllPlanes, ZPixmap);
    oatmeal::gui::Image img{int(w), int(h)};
    for (uint32_t y = 0; y < h; y++) for (uint32_t x = 0; x < w; x++) img.px[y * w + x] = uint32_t(XGetPixel(im, int(x), int(y))) & 0xffffff;
    XDestroyImage(im);
    return img;
  }
};
#endif

struct Out { std::vector<std::string> log; };
static bool outPush(const clap_output_events_t* o, const clap_event_header_t* h) {
  auto* out = static_cast<Out*>(o->ctx);
  char b[96];
  if (h->type == CLAP_EVENT_PARAM_VALUE) {
    auto* e = reinterpret_cast<const clap_event_param_value_t*>(h);
    std::snprintf(b, sizeof b, "value %u=%.4f", e->param_id, e->value);
  } else if (h->type == CLAP_EVENT_PARAM_GESTURE_BEGIN || h->type == CLAP_EVENT_PARAM_GESTURE_END) {
    std::snprintf(b, sizeof b, "%s %u", h->type == CLAP_EVENT_PARAM_GESTURE_BEGIN ? "begin" : "end",
                  reinterpret_cast<const clap_event_param_gesture_t*>(h)->param_id);
  } else std::snprintf(b, sizeof b, "event %u", h->type);
  out->log.push_back(b);
  return true;
}
static uint32_t inSize(const clap_input_events_t*) { return 0; }
static const clap_event_header_t* inGet(const clap_input_events_t*, uint32_t) { return nullptr; }

static Out processBlock() {   // one audio block: the plugin applies queued GUI edits and reports them
  Out out;
  std::vector<float> L(512), R(512);
  float* ch[2] = {L.data(), R.data()};
  clap_audio_buffer_t ob{}; ob.data32 = ch; ob.channel_count = 2;
  clap_input_events_t in{nullptr, inSize, inGet};
  clap_output_events_t oe{&out, outPush};
  clap_process_t pr{}; pr.frames_count = 512; pr.audio_outputs = &ob; pr.audio_outputs_count = 1; pr.in_events = &in; pr.out_events = &oe;
  gPlugin->process(gPlugin, &pr);
  return out;
}

int main(int argc, char** argv) {
  if (argc < 3) { std::fprintf(stderr, "usage: clap_gui_test PLUGIN.clap OUT_PREFIX\n"); return 2; }
  void* h = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
  auto* entry = h ? (const clap_plugin_entry_t*)dlsym(h, "clap_entry") : nullptr;
  if (!entry || !entry->init(argv[1])) { std::fprintf(stderr, "cannot load plugin\n"); return 1; }
  auto* fac = (const clap_plugin_factory_t*)entry->get_factory(CLAP_PLUGIN_FACTORY_ID);
  const clap_plugin_t* p = gPlugin = fac->create_plugin(fac, &kHost, fac->get_plugin_descriptor(fac, 0)->id);
  p->init(p); p->activate(p, 44100, 32, 512); p->start_processing(p);
  auto* gui = (const clap_plugin_gui_t*)p->get_extension(p, CLAP_EXT_GUI);
  auto* timer = (const clap_plugin_timer_support_t*)p->get_extension(p, CLAP_EXT_TIMER_SUPPORT);
  auto* params = (const clap_plugin_params_t*)p->get_extension(p, CLAP_EXT_PARAMS);
  if (!gui || !timer) { std::fprintf(stderr, "no gui / timer extension\n"); return 1; }
  HostWindow hw;
  if (!gui->create(p, hw.window().api, false)) { std::fprintf(stderr, "gui create failed\n"); return 1; }
  uint32_t w, hgt; gui->get_size(p, &w, &hgt);
  std::printf("gui size %ux%u\n", w, hgt);
  if (!hw.open(w, hgt)) { std::fprintf(stderr, "no display / parent window\n"); return 1; }
  const clap_window_t cw = hw.window();
  if (!gui->set_parent(p, &cw)) { std::fprintf(stderr, "set_parent failed\n"); return 1; }
  gui->show(p);
  if (!hw.findChild()) { std::fprintf(stderr, "no child window\n"); return 1; }
  auto pump = [&] { hw.sync(); for (int i = 0; i < 3; i++) timer->on_timer(p, 0); hw.sync(); };
  auto shot = [&](const std::string& name) {
    pump();
    oatmeal::gui::savePng(std::string(argv[2]) + "-" + name + ".png", hw.grab(w, hgt));
  };
  auto send = [&](Ev type, int x, int y, unsigned button, bool held = false) {
    hw.send(type, x, y, button, held);
    pump();
  };
  shot("main");
  // find the skin's placements of "Gain" (knob) and "midipage" (page button) to aim the mouse
  oatmeal::gui::Skin skin;
  std::string so = argv[1]; so = so.substr(0, so.find_last_of("/\\") + 1) + "oatmeal skins/default.oms";
  if (const char* env = std::getenv("OATMEAL_SKIN")) so = env;
  skin.load(so);
  int gx = -1, gy = -1, mx = -1, my = -1;
  for (auto& pl : skin.placements) {
    if (pl.action == "Gain") { gx = pl.x + 5; gy = pl.y + 5; }
    if (pl.action == "midipage" && mx < 0) { mx = pl.x + 5; my = pl.y + 5; }
  }
  double before, after;
  params->get_value(p, 108, &before);
  send(Press, gx, gy, 1);
  for (int k = 1; k <= 10; k++) send(Motion, gx, gy - 4 * k, 0, true);   // drag up 40 px
  send(Release, gx, gy - 40, 1);
  shot("drag");
  Out out = processBlock();
  params->get_value(p, 108, &after);
  std::printf("Output gain (id 108): %.4f -> %.4f after dragging its knob up 40 px; %zu output events:", before, after, out.log.size());
  for (size_t i = 0; i < out.log.size(); i++) if (i < 3 || i + 2 >= out.log.size()) std::printf(" [%s]", out.log[i].c_str());
  std::printf("\n");
  send(Press, mx, my, 1); send(Release, mx, my, 1);
  shot("midi");
  // waveform 1 editor: open its page, draw a falling line across the box, open the context menu
  auto* state = (const clap_plugin_state_t*)p->get_extension(p, CLAP_EXT_STATE);
  auto saveState = [&] {
    static std::vector<uint8_t> buf;
    buf.clear();
    clap_ostream_t os{&buf, [](const clap_ostream_t* o, const void* d, uint64_t n) -> int64_t {
      auto* b = static_cast<std::vector<uint8_t>*>(o->ctx); b->insert(b->end(), (const uint8_t*)d, (const uint8_t*)d + n); return int64_t(n); }};
    state->save(p, &os);
    return buf;
  };
  const auto st0 = saveState();
  int wx = -1, wy = -1;
  for (auto& pl : skin.placements) if (pl.action == "wfe1page" && wx < 0) { wx = pl.x + 5; wy = pl.y + 5; }
  send(Press, wx, wy, 1); send(Release, wx, wy, 1);
  const auto& wb = skin.wave[0];
  send(Press, wb.x + 2, wb.y + 2, 1);
  for (int k = 1; k <= 20; k++) send(Motion, wb.x + 2 + k * (wb.w - 4) / 20, wb.y + 2 + k * (wb.h - 4) / 20, 0, true);
  send(Release, wb.x + wb.w - 2, wb.y + wb.h - 2, 1);
  processBlock();
  const bool waveChanged = saveState() != st0;
  std::printf("waveform drawing changed the saved state: %s\n", waveChanged ? "yes" : "NO");
  send(Press, wb.x + wb.w / 3, wb.y + wb.h / 3, 3); send(Release, wb.x + wb.w / 3, wb.y + wb.h / 3, 3);
  send(Motion, wb.x + wb.w / 3 + 10, wb.y + wb.h / 3 + 12, 0);
  shot("wave");
  // file actions through a stand-in dialog program (FAKE_DIALOG_OUT = path it "chooses"): save bank, then load it back
  bool fileOk = true;
#if defined(_WIN32) || defined(__APPLE__)
  if (const char* out = nullptr) {   // modal native dialogs: no stand-in program possible
#else
  if (const char* out = std::getenv("FAKE_DIALOG_OUT")) {
#endif
    auto click = [&](const char* action) {
      for (auto& pl : skin.placements) if (pl.action == action) {
        send(Press, pl.x + 3, pl.y + 3, 1); send(Release, pl.x + 3, pl.y + 3, 1); return true; }
      return false;
    };
    std::remove(out);
    send(Press, 1, 1, 1); send(Release, 1, 1, 1);   // close the context menu
    click("SaveBank");
    for (int i = 0; i < 100; i++) { pump(); usleep(10000); FILE* f = std::fopen(out, "rb"); if (f) { std::fclose(f); break; } }
    FILE* f = std::fopen(out, "rb");
    long sz = 0;
    if (f) { std::fseek(f, 0, SEEK_END); sz = std::ftell(f); std::fclose(f); }
    std::printf("save bank via dialog: %ld bytes\n", sz);
    fileOk = sz == 0xa2210;
  }
  // Random patch: the original's generator into the current slot (no dialog unless a rare question comes up)
  bool randomOk = false;
  {
    send(Press, 1, 1, 1); send(Release, 1, 1, 1);   // close any menu
    const auto before = saveState();
    for (auto& pl : skin.placements)
      if (strcasecmp(pl.action.c_str(), "RandomPatch") == 0) { send(Press, pl.x + 3, pl.y + 3, 1); send(Release, pl.x + 3, pl.y + 3, 1); break; }
    processBlock();
    randomOk = saveState() != before;
    std::printf("random patch changed the saved state: %s\n", randomOk ? "yes" : "NO");
    shot("random");
  }
  gui->destroy(p);
  p->stop_processing(p); p->deactivate(p); p->destroy(p);
  entry->deinit();
  const bool ok = fileOk && randomOk && waveChanged && after > before + 0.1 && out.log.size() >= 3 && out.log.front().rfind("begin", 0) == 0;
  std::printf("%s\n", ok ? "GUI test passed" : "GUI test FAILED");
  return ok ? 0 : 1;
}
