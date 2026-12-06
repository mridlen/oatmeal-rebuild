// Oatmeal rebuild GUI — editor (see editor.h)
#include "editor.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include "../src/param.h"

namespace oatmeal::gui {

namespace {
float rdF(const uint8_t* d, int off) { float f; std::memcpy(&f, d + off, 4); return f; }
float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
constexpr int kParamX = 196, kParamY = 197, kParamXCC = 206, kParamYCC = 215;
}  // namespace

// ---- text ----
int Editor::textWidth(int fi, const std::string& s) const {
  if (fi < 0 || fi >= int(skin_.fonts.size())) return 0;
  const Font& f = skin_.fonts[fi];
  if (f.img < 0) return 0;
  const Image& src = skin_.images[f.img];
  int w = 0;
  for (unsigned char c : s) {
    const int i = int(c) - f.start;
    if (i < 0 || i >= f.count) { w += f.cw; continue; }
    const int cx = f.x + (i % f.perLine) * f.stepX, cy = f.y + (i / f.perLine) * f.stepY;
    int cw = f.cw;
    for (int x = 0; x < f.cw; x++) if (src.at(cx + x, cy) == f.delimiter) { cw = x; break; }
    w += cw;
  }
  return w;
}

void Editor::drawText(Image& fb, int fi, int x, int y, const std::string& s, int maxW) const {
  if (fi < 0 || fi >= int(skin_.fonts.size())) return;
  const Font& f = skin_.fonts[fi];
  if (f.img < 0) return;
  const Image& src = skin_.images[f.img];
  const int x0 = x;
  for (unsigned char c : s) {
    int i = int(c) - f.start;
    if (i < 0 || i >= f.count) i = ' ' - f.start;
    if (i < 0 || i >= f.count) continue;
    const int cx = f.x + (i % f.perLine) * f.stepX, cy = f.y + (i / f.perLine) * f.stepY;
    int cw = f.cw;
    for (int k = 0; k < f.cw; k++) if (src.at(cx + k, cy) == f.delimiter) { cw = k; break; }
    if (maxW > 0 && x + cw - x0 > maxW) break;
    fb.blit(src, cx, cy, cw, f.ch, x, y);
    x += cw;
  }
}

// ---- boxes ----
// velocity / aftertouch curve: 64 values 0..1, area under the curve filled
void Editor::drawCurve(Image& fb, const Box& b, const float* d) const {
  const uint32_t area = b.colour("area");
  for (int x = 0; x < b.w; x++) {
    const float t = b.w > 1 ? float(x) / float(b.w - 1) * 63.f : 0.f;
    const int i0 = std::min(63, int(t)), i1 = std::min(63, i0 + 1);
    const float fr = t - float(i0);
    const float v = clamp01((1 - fr) * d[i0] + fr * d[i1]);
    const int hgt = int(std::lround(v * float(b.h)));
    fb.fill(b.x + x, b.y + b.h - hgt, 1, hgt, area);
  }
}

// user waveform (-1..1 around the centre line) / LFO shape (0..1, quarter grid): 512 values as a polyline
void Editor::drawTable(Image& fb, const Box& b, const float* d, bool lfo) const {
  const uint32_t line = b.colour("line"), shape = b.colour("shape");
  if (lfo) {
    for (int k = 1; k < 4; k++) { const int gx = b.x + k * b.w / 4; fb.line(gx, b.y, gx, b.y + b.h - 1, line); }
    fb.line(b.x, b.y + b.h / 2, b.x + b.w - 1, b.y + b.h / 2, line);
  } else {
    fb.line(b.x, b.y + b.h / 2, b.x + b.w - 1, b.y + b.h / 2, line);
  }
  int px = 0, py = 0;
  for (int x = 0; x < b.w; x++) {
    const int i = std::min(511, x * 512 / std::max(1, b.w));
    const float lo = lfo ? 0.f : -1.f;
    float v = (d[i] - lo) / (1.f - lo);
    v = clamp01(v);
    const int y = b.y + b.h - 1 - int(std::lround(v * float(b.h - 1)));
    if (x) fb.line(px, py, b.x + x, y, shape);
    px = b.x + x; py = y;
  }
}

// ---- table editing (draw with the left button, context menu on the right) ----
std::vector<float>& Editor::clipboard() { static std::vector<float> c; return c; }

Editor::TableInfo Editor::tableInfo(int t) const {
  switch (t) {
    case 0: return {&skin_.velobox, 0x256c, 64, 0, 1, false};
    case 1: return {&skin_.touchbox, 0x266c, 64, 0, 1, false};
    case 2: case 3: return {&skin_.wave[t - 2], 0x10 + 0x800 * (t - 2), 512, -1, 1, true};
    case 4: case 5: return {&skin_.lfo[t - 4], t == 4 ? 0x1018 : 0x1818, 512, 0, 1, true};
  }
  return {nullptr, 0, 0, 0, 1, false};
}

int Editor::tableAt(int x, int y) const {
  for (int t = 0; t < 6; t++) {
    const Box* b = tableInfo(t).box;
    if (b->present && visible(b->pages) && x >= b->x && y >= b->y && x < b->x + b->w && y < b->y + b->h) return t;
  }
  return -1;
}

const float* Editor::tableData(int t) const {
  if (te_.table == t && te_.generation == model_.generation() && !te_.buf.empty()) return te_.buf.data();
  return reinterpret_cast<const float*>(model_.programData() + tableInfo(t).off);
}

void Editor::beginTableEdit(int t) {
  const TableInfo ti = tableInfo(t);
  const float* cur = tableData(t);
  std::vector<float> now(cur, cur + ti.n);
  if (te_.table != t || te_.generation != model_.generation()) { te_.revert = now; te_.undo = now; }
  te_.table = t; te_.generation = model_.generation();
  te_.buf = now;
}

void Editor::drawPoint(int x, int y, bool first) {
  const TableInfo ti = tableInfo(te_.table);
  const Box& b = *ti.box;
  const int i = std::max(0, std::min(ti.n - 1, (x - b.x) * ti.n / std::max(1, b.w)));
  const float t = 1.f - float(y - b.y) / float(std::max(1, b.h - 1));
  const float v = std::max(ti.lo, std::min(ti.hi, ti.lo + clamp01(t) * (ti.hi - ti.lo)));
  if (first) { te_.buf[i] = v; }
  else {   // fill every entry between the last point and this one
    const int a = te_.lastI, n = std::abs(i - a);
    for (int k = 0; k <= n; k++) {
      const int j = a + (i > a ? k : -k);
      te_.buf[j] = n ? te_.lastV + (v - te_.lastV) * float(k) / float(n) : v;
    }
  }
  te_.lastI = i; te_.lastV = v;
}

void Editor::applyTable() {
  const TableInfo ti = tableInfo(te_.table);
  model_.setTable(ti.off, te_.buf.data(), ti.n);
}

void Editor::openMenu(int t, int x, int y) {
  menu_ = Menu();
  menu_.open = true; menu_.table = t; menu_.x = x; menu_.y = y;
  menu_.items = {"Undo", "Revert", "Copy", "Paste", "Fix", "Soften"};
  if (t < 2) menu_.items.push_back("Linear");
  else for (const char* p : {"Sine", "Saw", "Square", "Triangle", "Random"}) menu_.items.push_back(p);
}

void Editor::menuAction(int item) {
  const int t = menu_.table;
  menu_.open = false;
  if (item < 0 || item >= int(menu_.items.size())) return;
  const std::string a = menu_.items[item];
  const TableInfo ti = tableInfo(t);
  const std::vector<float> before(tableData(t), tableData(t) + ti.n);
  beginTableEdit(t);
  std::vector<float>& v = te_.buf;
  const int n = ti.n;
  const double kPi = 3.14159265358979323846;
  auto fromBipolar = [&](double x) { return float(ti.lo + (x + 1) * 0.5 * (ti.hi - ti.lo)); };
  if (a == "Undo") { v = te_.undo; }
  else if (a == "Revert") { v = te_.revert; }
  else if (a == "Copy") { clipboard() = v; return; }
  else if (a == "Paste") {
    const auto& c = clipboard();
    if (c.empty()) return;
    for (int i = 0; i < n; i++) v[i] = std::max(ti.lo, std::min(ti.hi, c[size_t(i) * c.size() / size_t(n)]));
  }
  else if (a == "Fix") {
    if (ti.lo < 0) {   // waveform: remove DC, peak to 1
      double m = 0; for (float x : v) m += x; m /= n;
      double pk = 0; for (float& x : v) { x = float(x - m); pk = std::max(pk, double(std::fabs(x))); }
      if (pk > 0) for (float& x : v) x = float(x / pk);
    } else {           // 0..1 range: min -> 0, max -> 1
      const auto [mn, mx] = std::minmax_element(v.begin(), v.end());
      const float lo = *mn, hi = *mx;
      if (hi > lo) for (float& x : v) x = (x - lo) / (hi - lo);
    }
  }
  else if (a == "Soften") {
    const std::vector<float> o = v;
    for (int i = 0; i < n; i++) {
      const int l = ti.wrap ? (i + n - 1) % n : std::max(0, i - 1), r = ti.wrap ? (i + 1) % n : std::min(n - 1, i + 1);
      v[i] = 0.25f * o[l] + 0.5f * o[i] + 0.25f * o[r];
    }
  }
  else if (a == "Linear") { for (int i = 0; i < n; i++) v[i] = float(i) / float(n - 1); }
  else if (a == "Sine") { for (int i = 0; i < n; i++) v[i] = fromBipolar(std::sin(2 * kPi * i / n)); }
  else if (a == "Saw") { for (int i = 0; i < n; i++) v[i] = fromBipolar(2.0 * i / n - 1); }
  else if (a == "Square") { for (int i = 0; i < n; i++) v[i] = fromBipolar(i < n / 2 ? 1 : -1); }
  else if (a == "Triangle") { for (int i = 0; i < n; i++) { const double p = double(i) / n; v[i] = fromBipolar(p < 0.5 ? 4 * p - 1 : 3 - 4 * p); } }
  else if (a == "Random") {   // random points, softened
    static uint32_t seed = 12345;
    for (float& x : v) { seed = seed * 1103515245u + 12345u; x = fromBipolar(double((seed >> 9) & 0xffff) / 32767.5 - 1); }
    for (int pass = 0; pass < 6; pass++) {
      const std::vector<float> o = v;
      for (int i = 0; i < n; i++) v[i] = 0.25f * o[(i + n - 1) % n] + 0.5f * o[i] + 0.25f * o[(i + 1) % n];
    }
  }
  te_.undo = before;
  applyTable();
}

void Editor::drawMenu(Image& fb) const {
  if (!menu_.open || skin_.status.font < 0) return;
  const Font& f = skin_.fonts[skin_.status.font];
  int w = 0;
  for (auto& it : menu_.items) w = std::max(w, textWidth(skin_.status.font, it));
  w += 8;
  const int ih = f.ch + 3, h = ih * int(menu_.items.size()) + 4;
  const int x = std::min(menu_.x, skin_.w - w - 1), y = std::min(menu_.y, skin_.h - h - 1);
  const Box& b = *tableInfo(menu_.table).box;
  const uint32_t bg = skin_.images[f.img].at(f.x + f.cw - 1, f.y + f.ch - 1), fg = b.colour("shape", b.colour("area"));
  fb.fill(x, y, w, h, bg);
  fb.line(x, y, x + w - 1, y, fg); fb.line(x, y + h - 1, x + w - 1, y + h - 1, fg);
  fb.line(x, y, x, y + h - 1, fg); fb.line(x + w - 1, y, x + w - 1, y + h - 1, fg);
  for (int i = 0; i < int(menu_.items.size()); i++) {
    if (i == menu_.hover) fb.fill(x + 1, y + 2 + i * ih, w - 2, ih, fg);
    drawText(fb, skin_.status.font, x + 4, y + 3 + i * ih, menu_.items[i], w - 6);
  }
}

void Editor::drawXY(Image& fb) const {
  const Box& b = skin_.xy;
  const uint32_t l1 = b.colour("line1"), l2 = b.colour("line2");
  const int cx = b.x + b.w / 2, cy = b.y + b.h / 2;
  fb.line(b.x, cy, b.x + b.w - 1, cy, l1);
  fb.line(cx, b.y, cx, b.y + b.h - 1, l1);
  const int px = b.x + int(std::lround(model_.param(kParamX) * float(b.w - 1)));
  const int py = b.y + b.h - 1 - int(std::lround(model_.param(kParamY) * float(b.h - 1)));
  for (int k = 0; k < 4; k++) fb.line(k & 1 ? b.x + b.w - 1 : b.x, k & 2 ? b.y + b.h - 1 : b.y, px, py, l2);
  for (int a = 0; a < 24; a++) {   // the little circle
    const double t = a * 2 * M_PI / 24;
    fb.set(px + int(std::lround(3 * std::cos(t))), py + int(std::lround(3 * std::sin(t))), l2);
  }
}

// ---- controls ----
float Editor::knobValue(const Placement& p) const { return p.param >= 0 ? model_.param(p.param) : 0.f; }

void Editor::render(Image& fb) {
  if (fb.w != skin_.w || fb.h != skin_.h) fb = Image(skin_.w, skin_.h);
  const int bg = page_ < int(skin_.pageBg.size()) ? skin_.pageBg[page_] : -1;
  if (bg >= 0) fb.blit(skin_.images[bg], 0, 0, skin_.w, skin_.h, 0, 0);
  else fb.fill(0, 0, fb.w, fb.h, 0);
  const uint8_t* d = model_.programData();
  for (int i = 0; i < int(skin_.placements.size()); i++) {
    const Placement& p = skin_.placements[i];
    if (!visible(p.pages)) continue;
    const Control& c = skin_.controls[p.control];
    if (c.img < 0) continue;
    const Image& src = skin_.images[c.img];
    int frame = 0;
    switch (c.type) {
      case CtlType::Switch: {
        if (p.param < 0) break;
        const int n = paramStepCount(p.param);
        frame = n ? paramStep(d, p.param) : (model_.param(p.param) >= 0.5f ? 1 : 0);
        break;
      }
      case CtlType::Knob: frame = int(std::lround(knobValue(p) * float(c.frames - 1))); break;
      case CtlType::Button: frame = pressed_ == i ? 1 : 0; break;
      case CtlType::PageButton: frame = (pressed_ == i || p.targetPage == page_) ? 1 : 0; break;
      case CtlType::Slider: {
        fb.blit(src, c.fx[0], c.fy[0], c.w, c.h, p.x, p.y);
        float v = knobValue(p);
        int off;
        const int range = (c.horizontal ? c.w - c.handleW : c.h - c.handleH);
        if (c.quantSteps > 1) {
          const int n = paramStepCount(p.param);
          const int step = n ? paramStep(d, p.param) : int(std::lround(v * float(c.quantSteps - 1)));
          off = c.quantOffset + std::min(step, c.quantSteps - 1) * c.quantWidth;
        } else {
          off = int(std::lround((c.horizontal ? v : 1 - v) * float(range)));
        }
        if (c.horizontal) fb.blit(src, c.handleX, c.handleY, c.handleW, c.handleH, p.x + off, p.y + (c.h - c.handleH) / 2);
        else fb.blit(src, c.handleX, c.handleY, c.handleW, c.handleH, p.x + (c.w - c.handleW) / 2, p.y + off);
        continue;
      }
      case CtlType::CcSelect: {
        if (p.param >= 0) drawText(fb, c.font, p.x, p.y, model_.paramText(p.param, model_.param(p.param)), 0);
        continue;
      }
    }
    frame = std::max(0, std::min(frame, c.frames - 1));
    fb.blit(src, c.fx[frame], c.fy[frame], c.w, c.h, p.x, p.y);
  }
  for (int t = 0; t < 6; t++) {
    const TableInfo ti = tableInfo(t);
    if (!ti.box->present || !visible(ti.box->pages)) continue;
    if (t < 2) drawCurve(fb, *ti.box, tableData(t));
    else drawTable(fb, *ti.box, tableData(t), t >= 4);
  }
  if (skin_.xy.present && visible(skin_.xy.pages)) drawXY(fb);
  if (skin_.cc.present && visible(skin_.cc.pages)) {
    drawText(fb, skin_.cc.font, skin_.cc.hx, skin_.cc.hy, model_.paramText(kParamXCC, model_.param(kParamXCC)), 0);
    drawText(fb, skin_.cc.font, skin_.cc.vx, skin_.cc.vy, model_.paramText(kParamYCC, model_.param(kParamYCC)), 0);
  }
  if (skin_.status.present) {
    const auto& s = skin_.status;
    if (bg >= 0) fb.blit(skin_.images[bg], s.x, s.y, s.w, s.h, s.x, s.y);
    drawText(fb, s.font, s.x, s.y, statusText(), s.w);
  }
  drawMenu(fb);
}

std::string Editor::statusText() const {
  const std::string msg = model_.message();
  if (!msg.empty()) return msg;
  if (menu_.open) return "Choose an option";
  if (hoverTable_ >= 0 || drawing_) return "Draw with the left mouse button; right click for options";
  const int h = drag_ >= 0 ? drag_ : hover_;
  if (h >= 0) {
    const Placement& p = skin_.placements[h];
    if (p.param >= 0) return std::string(paramName(p.param)) + ": " + model_.paramText(p.param, model_.param(p.param));
    if (p.targetPage >= 0) return skin_.pageDesc[p.targetPage];
    if (p.special >= 0) {
      static const char* const kDesc[kNumSpecials] = {"About", "Edit waveform 1", "Edit waveform 2", "Edit LFO shape 1",
          "Edit LFO shape 2", "Random patch", "Previous patch", "Next patch", "Panic (all notes off)", "Reset patch",
          "Save patch", "Load patch", "Save bank", "Load bank", "Select skin"};
      return kDesc[p.special];
    }
  }
  if (hoverBox_ == 1 || xyDrag_) {
    char b[96];
    std::snprintf(b, sizeof b, "XY: %s, %s", model_.paramText(kParamX, model_.param(kParamX)).c_str(),
                  model_.paramText(kParamY, model_.param(kParamY)).c_str());
    return b;
  }
  char b[96];
  std::snprintf(b, sizeof b, "Program %02d: %s", model_.program() + 1, model_.programName(model_.program()).c_str());
  return b;
}

// ---- input ----
int Editor::hit(int x, int y) const {
  for (int i = int(skin_.placements.size()) - 1; i >= 0; i--) {
    const Placement& p = skin_.placements[i];
    if (!visible(p.pages)) continue;
    const Control& c = skin_.controls[p.control];
    int w = c.w, h = c.h;
    if (c.type == CtlType::CcSelect) { w = textWidth(c.font, "000"); h = c.font >= 0 ? skin_.fonts[c.font].ch : 8; }
    if (x >= p.x && y >= p.y && x < p.x + w && y < p.y + h) return i;
  }
  return -1;
}

void Editor::xyTo(int x, int y) {
  const Box& b = skin_.xy;
  model_.setParam(kParamX, clamp01(float(x - b.x) / float(std::max(1, b.w - 1))));
  model_.setParam(kParamY, clamp01(1.f - float(y - b.y) / float(std::max(1, b.h - 1))));
}

void Editor::mouseDown(int x, int y, int button, int mods) {
  if (menu_.open) { menuAction(menu_.hover); return; }
  const int t = tableAt(x, y);
  if (t >= 0 && hit(x, y) < 0) {
    if (button == 3) { openMenu(t, x, y); return; }
    if (button == 1) { beginTableEdit(t); te_.undo = te_.buf; drawing_ = true; drawPoint(x, y, true); }
    return;
  }
  const int i = hit(x, y);
  if (i < 0) {
    const Box& b = skin_.xy;
    if (b.present && visible(b.pages) && x >= b.x && y >= b.y && x < b.x + b.w && y < b.y + b.h && button == 1) {
      xyDrag_ = true;
      model_.beginEdit(kParamX); model_.beginEdit(kParamY);
      xyTo(x, y);
    }
    return;
  }
  const Placement& p = skin_.placements[i];
  const Control& c = skin_.controls[p.control];
  switch (c.type) {
    case CtlType::Switch: case CtlType::CcSelect: {
      if (p.param < 0) break;
      const int n = paramStepCount(p.param);
      const int dir = button == 3 ? -1 : 1;
      model_.beginEdit(p.param);
      if (n) {
        const int s = (paramStep(model_.programData(), p.param) + dir + n) % n;
        model_.setParam(p.param, paramNormForStep(p.param, s));
      } else {
        model_.setParam(p.param, model_.param(p.param) >= 0.5f ? 0.f : 1.f);
      }
      model_.endEdit(p.param);
      break;
    }
    case CtlType::Knob: case CtlType::Slider:
      if (p.param < 0) break;
      drag_ = i; dragX_ = x; dragY_ = y; dragV_ = model_.param(p.param);
      model_.beginEdit(p.param);
      if (c.type == CtlType::Slider) dragTo(x, y, mods);   // sliders jump to the mouse
      break;
    case CtlType::Button: case CtlType::PageButton:
      pressed_ = i;
      break;
  }
}

void Editor::dragTo(int x, int y, int mods) {
  const Placement& p = skin_.placements[drag_];
  const Control& c = skin_.controls[p.control];
  float v;
  if (c.type == CtlType::Slider) {
    const int pos = c.horizontal ? x - p.x : y - p.y;
    if (c.quantSteps > 1) {
      const int step = std::max(0, std::min(c.quantSteps - 1, (pos - c.quantOffset) / std::max(1, c.quantWidth)));
      const int n = paramStepCount(p.param);
      v = n ? paramNormForStep(p.param, step) : float(step) / float(c.quantSteps - 1);
    } else {
      const int range = std::max(1, c.horizontal ? c.w - c.handleW : c.h - c.handleH);
      const float t = float(pos - (c.horizontal ? c.handleW : c.handleH) / 2) / float(range);
      v = clamp01(c.horizontal ? t : 1 - t);
    }
  } else {   // knob: relative drag, multipliers from the skin (per pixel, in percent of the range)
    const float mul = (mods & kShift) ? c.shiftMul : (mods & kCtrl) ? c.ctrlMul : c.baseMul;
    const int primary = c.horizontal ? x - dragX_ : dragY_ - y, secondary = c.horizontal ? dragY_ - y : x - dragX_;
    v = clamp01(dragV_ + (float(primary) * mul + float(secondary) * c.sideMul) * 0.01f);
    dragV_ = v; dragX_ = x; dragY_ = y;
  }
  model_.setParam(p.param, v);
}

void Editor::mouseMove(int x, int y, int mods) {
  if (menu_.open) {
    const Font& f = skin_.fonts[std::max(0, skin_.status.font)];
    int w = 0;
    for (auto& it : menu_.items) w = std::max(w, textWidth(skin_.status.font, it));
    w += 8;
    const int ih = f.ch + 3, h = ih * int(menu_.items.size()) + 4;
    const int mx = std::min(menu_.x, skin_.w - w - 1), my = std::min(menu_.y, skin_.h - h - 1);
    menu_.hover = (x >= mx && x < mx + w && y >= my + 2 && y < my + 2 + ih * int(menu_.items.size())) ? (y - my - 2) / ih : -1;
    return;
  }
  if (drawing_) { drawPoint(x, y, false); return; }
  hoverTable_ = tableAt(x, y);
  if (xyDrag_) { xyTo(x, y); return; }
  if (drag_ >= 0) { dragTo(x, y, mods); return; }
  hover_ = hit(x, y);
  const Box& b = skin_.xy;
  hoverBox_ = (hover_ < 0 && b.present && visible(b.pages) && x >= b.x && y >= b.y && x < b.x + b.w && y < b.y + b.h) ? 1 : 0;
}

void Editor::mouseUp(int x, int y, int, int) {
  if (drawing_) { drawing_ = false; applyTable(); return; }
  if (xyDrag_) { xyDrag_ = false; model_.endEdit(kParamX); model_.endEdit(kParamY); return; }
  if (drag_ >= 0) { model_.endEdit(skin_.placements[drag_].param); drag_ = -1; return; }
  if (pressed_ >= 0) {
    const int i = pressed_;
    pressed_ = -1;
    if (hit(x, y) != i) return;
    const Placement& p = skin_.placements[i];
    if (skin_.controls[p.control].type == CtlType::PageButton) {
      if (p.targetPage >= 0) page_ = (page_ == p.targetPage && p.targetPage != 0) ? 0 : p.targetPage;
    } else if (p.special >= 0) {
      if (p.special >= kEditWave1 && p.special <= kEditLFO2) {   // edit buttons open the matching editor page
        static const char* const kPages[] = {"wfe1page", "wfe2page", "lfoe1page", "lfoe2page"};
        const int pg = skin_.pageIndex(kPages[p.special - kEditWave1]);
        if (pg >= 0) page_ = page_ == pg ? 0 : pg;
      }
      model_.special(p.special);
    }
  }
}

void Editor::wheel(int x, int y, int steps, int mods) {
  const int i = hit(x, y);
  if (i < 0) return;
  const Placement& p = skin_.placements[i];
  if (p.param < 0) return;
  const Control& c = skin_.controls[p.control];
  model_.beginEdit(p.param);
  if (c.type == CtlType::Knob) {
    model_.setParam(p.param, clamp01(model_.param(p.param) + float(steps) * ((mods & kShift) ? 0.001f : 0.01f)));
  } else {
    const int n = paramStepCount(p.param);
    if (n) model_.setParam(p.param, paramNormForStep(p.param, std::max(0, std::min(n - 1, paramStep(model_.programData(), p.param) + steps))));
  }
  model_.endEdit(p.param);
}

}  // namespace oatmeal::gui
