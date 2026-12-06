// Oatmeal rebuild GUI — skin loader (see skin.h)
#include "skin.h"
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include "action_names.h"
#include "preset.h"   // readFile

namespace oatmeal::gui {

namespace {

struct Section { std::string type; std::vector<std::pair<std::string, std::string>> kv; };

std::string trim(const std::string& s) {
  const auto a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
  return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}
std::string lower(std::string s) { for (auto& c : s) c = char(std::tolower((unsigned char)c)); return s; }
std::vector<int> ints(const std::string& s) {
  std::vector<int> v;
  std::stringstream ss(s);
  for (std::string t; std::getline(ss, t, ',');) { t = trim(t); if (!t.empty()) v.push_back(std::atoi(t.c_str())); }
  return v;
}
uint32_t colour(const std::string& s) { auto v = ints(s); v.resize(3, 0); return rgb(v[0], v[1], v[2]); }

}  // namespace

int actionParam(const std::string& name) {
  for (int i = 0; i < 342; i++) if (lower(kActionNames[i]) == lower(name)) return i;
  return -1;
}
int actionSpecial(const std::string& name) {
  for (int i = 0; i < kNumSpecials; i++) if (lower(kSpecialNames[i]) == lower(name)) return i;
  return -1;
}
int Skin::pageIndex(const std::string& name) const {
  for (size_t i = 0; i < pageNames.size(); i++) if (lower(pageNames[i]) == lower(name)) return int(i);
  return -1;
}
int Skin::fontIndex(const std::string& name) const {
  for (size_t i = 0; i < fonts.size(); i++) if (lower(fonts[i].name) == lower(name)) return int(i);
  return -1;
}

bool Skin::load(const std::string& omsPath) {
  const std::vector<uint8_t> file = readFile(omsPath);   // UTF-8 path on Windows too
  if (file.empty()) { error = "cannot open " + omsPath; return false; }
  std::istringstream in(std::string(file.begin(), file.end()));
  std::string dir = omsPath;
  {
    const auto s = dir.find_last_of("/\\");
    dir = s == std::string::npos ? "" : dir.substr(0, s + 1);
  }
  std::vector<Section> secs;
  for (std::string line; std::getline(in, line);) {
    line = trim(line);
    if (line.empty() || line[0] == '#') continue;
    if (line[0] == '@') { secs.push_back({lower(line.substr(1)), {}}); continue; }
    const auto eq = line.find('=');
    if (eq == std::string::npos || secs.empty()) continue;
    secs.back().kv.push_back({lower(trim(line.substr(0, eq))), trim(line.substr(eq + 1))});
  }
  std::map<std::string, int> imgCache;
  int lastImg = -1;
  auto image = [&](std::string rel) {
    std::replace(rel.begin(), rel.end(), '\\', '/');
    const std::string path = dir + rel;
    auto it = imgCache.find(path);
    if (it != imgCache.end()) return lastImg = it->second;
    Image im;
    if (!loadPng(path, im)) { if (error.empty()) error = "cannot load " + path; return lastImg = -1; }
    images.push_back(std::move(im));
    imgCache[path] = int(images.size()) - 1;
    return lastImg = int(images.size()) - 1;
  };
  auto each = [&](const char* type, auto fn) { for (auto& s : secs) if (s.type == type) fn(s); };

  bool gotGlobal = false;
  each("global", [&](Section& s) {
    if (gotGlobal) return;
    gotGlobal = true;
    for (auto& [k, v] : s.kv) {
      if (k == "size") { auto p = ints(v); if (p.size() >= 2) { w = p[0]; h = p[1]; } }
      else if (k == "background") pageBg[0] = image(v);
      else if (k == "maindesc") pageDesc[0] = v;
    }
  });
  each("page", [&](Section& s) {
    std::string name, desc; int bg = -1;
    for (auto& [k, v] : s.kv) {
      if (k == "name") name = v; else if (k == "background") bg = image(v); else if (k == "description") desc = v;
    }
    pageNames.push_back(name); pageDesc.push_back(desc); pageBg.push_back(bg);
  });
  each("font", [&](Section& s) {
    Font f; f.img = lastImg;
    for (auto& [k, v] : s.kv) {
      auto p = ints(v); p.resize(2, 0);
      if (k == "name") f.name = v;
      else if (k == "src") f.img = image(v);
      else if (k == "pos") { f.x = p[0]; f.y = p[1]; }
      else if (k == "startchar") f.start = p[0];
      else if (k == "numchars") f.count = p[0];
      else if (k == "size") { f.cw = p[0]; f.ch = p[1]; }
      else if (k == "charsperline") f.perLine = std::max(1, p[0]);
      else if (k == "step") { f.stepX = p[0]; f.stepY = p[1]; }
      else if (k == "delimiter") f.delimiter = colour(v);
    }
    fonts.push_back(f);
  });
  each("control", [&](Section& s) {
    Control c; c.img = lastImg;
    std::vector<int> xs, ys;
    for (auto& [k, v] : s.kv) {
      auto p = ints(v); p.resize(std::max<size_t>(p.size(), 3), 0);
      if (k == "name") c.name = v;
      else if (k == "type") {
        const std::string t = lower(v);
        c.type = t == "knob" ? CtlType::Knob : t == "slider" ? CtlType::Slider : t == "button" ? CtlType::Button
               : t == "pagebutton" ? CtlType::PageButton : t == "ccselect" ? CtlType::CcSelect : CtlType::Switch;
      }
      else if (k == "src") c.img = image(v);
      else if (k == "size") { c.w = p[0]; c.h = p[1]; }
      else if (k == "frames") c.frames = std::max(1, p[0]);
      else if (k == "x") xs = ints(v);
      else if (k == "y") ys = ints(v);
      else if (k == "basemul") c.baseMul = float(std::atof(v.c_str()));
      else if (k == "shiftmul") c.shiftMul = float(std::atof(v.c_str()));
      else if (k == "ctrlmul") c.ctrlMul = float(std::atof(v.c_str()));
      else if (k == "sidemul") c.sideMul = float(std::atof(v.c_str()));
      else if (k == "handlepos") { c.handleX = p[0]; c.handleY = p[1]; }
      else if (k == "handlesize") { c.handleW = p[0]; c.handleH = p[1]; }
      else if (k == "horizontal") c.horizontal = p[0] != 0;
      else if (k == "quant") { c.quantSteps = p[0]; c.quantWidth = p[1]; c.quantOffset = p[2]; }
      else if (k == "font") c.font = fontIndex(v);
    }
    if (xs.empty()) xs = {0};
    if (ys.empty()) ys = {0};
    while (int(xs.size()) < c.frames) xs.push_back(xs.back());
    while (int(ys.size()) < c.frames) {
      const int step = ys.size() >= 2 ? ys[ys.size() - 1] - ys[ys.size() - 2] : c.h;
      ys.push_back(ys.back() + step);
    }
    c.fx = xs; c.fy = ys;
    controls.push_back(c);
  });

  PageSet curPages = kAllPages;   // carried over between placing sections
  auto pages = [&](const std::string& v) {
    PageSet m = 0;
    std::stringstream ss(v);
    for (std::string t; std::getline(ss, t, ',');) {
      t = trim(t);
      if (lower(t) == "all") return kAllPages;
      const int i = pageIndex(t);
      if (i >= 0 && i < 64) m |= PageSet(1) << i;
    }
    return m;
  };
  int lastCtl = -1;
  each("placement", [&](Section& s) {
    Placement p;
    for (auto& [k, v] : s.kv) {
      if (k == "control") {
        lastCtl = -1;
        for (size_t i = 0; i < controls.size(); i++) if (lower(controls[i].name) == lower(v)) lastCtl = int(i);
      }
      else if (k == "action") p.action = v;
      else if (k == "pos") { auto q = ints(v); q.resize(2, 0); p.x = q[0]; p.y = q[1]; }
      else if (k == "page") curPages = pages(v);
    }
    p.control = lastCtl;
    p.pages = curPages;
    p.param = actionParam(p.action);
    if (p.param < 0) p.special = actionSpecial(p.action);
    if (p.param < 0 && p.special < 0) p.targetPage = pageIndex(p.action);
    if (p.control >= 0) placements.push_back(p);
  });
  auto box = [&](const char* type, Box& b) {
    bool got = false;
    each(type, [&](Section& s) {
      if (got) return;
      got = b.present = true;
      for (auto& [k, v] : s.kv) {
        auto q = ints(v); q.resize(2, 0);
        if (k == "page") curPages = pages(v);
        else if (k == "pos") { b.x = q[0]; b.y = q[1]; }
        else if (k == "size") { b.w = q[0]; b.h = q[1]; }
        else if (k == "barwidth") b.barWidth = std::max(1, q[0]);
        else if (k == "bardist") b.barDist = q[0];
        else b.colours[k] = colour(v);
      }
      b.pages = curPages;
    });
  };
  box("velobox", velobox); box("touchbox", touchbox); box("waveform1", wave[0]); box("waveform2", wave[1]);
  box("lfo1", lfo[0]); box("lfo2", lfo[1]); box("xy", xy);
  bool got = false;
  each("cc", [&](Section& s) {
    if (got) return;
    got = cc.present = true;
    for (auto& [k, v] : s.kv) {
      auto q = ints(v); q.resize(2, 0);
      if (k == "font") cc.font = fontIndex(v);
      else if (k == "posh") { cc.hx = q[0]; cc.hy = q[1]; }
      else if (k == "posv") { cc.vx = q[0]; cc.vy = q[1]; }
      else if (k == "page") curPages = pages(v);
    }
    cc.pages = curPages;
  });
  got = false;
  each("statusbar", [&](Section& s) {
    if (got) return;
    got = status.present = true;
    for (auto& [k, v] : s.kv) {
      auto q = ints(v); q.resize(2, 0);
      if (k == "font") status.font = fontIndex(v);
      else if (k == "pos") { status.x = q[0]; status.y = q[1]; }
      else if (k == "size") { status.w = q[0]; status.h = q[1]; }
    }
  });
  if (w <= 0 || h <= 0) { if (error.empty()) error = "no size in @global"; return false; }
  return error.empty() || pageBg[0] >= 0;
}

}  // namespace oatmeal::gui
