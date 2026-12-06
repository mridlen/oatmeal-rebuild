// Oatmeal rebuild GUI — the original's skin format (.oms text file + PNGs; documented in the comments of
// "oatmeal skins/default.oms"). Sections are read type by type in the original's order (global, page, font, control,
// placement, velobox, touchbox, waveform1, waveform2, lfo1, lfo2, xy, cc, statusbar); "the last image referred to",
// the last control of a placement and the page list carry over from section to section in that order.
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>
#include "image.h"

namespace oatmeal::gui {

using PageSet = uint64_t;   // bit per page (0 = main); all bits = every page
constexpr PageSet kAllPages = ~PageSet(0);

struct Font {
  std::string name;
  int img = -1, x = 0, y = 0, start = 32, count = 96, cw = 8, ch = 8, perLine = 16, stepX = 8, stepY = 8;
  uint32_t delimiter = 0xff0000;
};

enum class CtlType { Switch, Knob, Slider, Button, PageButton, CcSelect };

struct Control {
  std::string name;
  CtlType type = CtlType::Switch;
  int img = -1, w = 0, h = 0, frames = 1;
  std::vector<int> fx, fy;                       // per-frame source positions (filled to `frames`)
  float baseMul = 0.35f, shiftMul = 0.05f, ctrlMul = 0.125f, sideMul = 0.025f;
  int handleX = 0, handleY = 0, handleW = 0, handleH = 0;
  bool horizontal = false;
  int quantSteps = 0, quantWidth = 0, quantOffset = 0;
  int font = -1;
};

// special actions (the original's second action table)
enum Special { kAbout, kEditWave1, kEditWave2, kEditLFO1, kEditLFO2, kRandomPatch, kPrevPatch, kNextPatch, kPanic,
               kResetPatch, kSavePatch, kLoadPatch, kSaveBank, kLoadBank, kSelectSkin, kNumSpecials };

struct Placement {
  int control = -1;
  std::string action;
  int param = -1, special = -1, targetPage = -1;  // what the action refers to
  int x = 0, y = 0;
  PageSet pages = kAllPages;
};

struct Box {                                      // velobox, touchbox, waveform1/2, lfo1/2, xy
  bool present = false;
  PageSet pages = kAllPages;
  int x = 0, y = 0, w = 0, h = 0;
  std::map<std::string, uint32_t> colours;        // area, shape, bgshape, magbars, phabars, line, line1, line2
  int barWidth = 1, barDist = 1;
  uint32_t colour(const std::string& k, uint32_t def = 0xffffff) const {
    auto i = colours.find(k); return i == colours.end() ? def : i->second;
  }
};

struct Skin {
  int w = 0, h = 0;
  std::vector<Image> images;
  std::vector<std::string> pageNames{"main"}, pageDesc{"Main"};
  std::vector<int> pageBg{-1};
  std::vector<Font> fonts;
  std::vector<Control> controls;
  std::vector<Placement> placements;
  Box velobox, touchbox, wave[2], lfo[2], xy;
  struct { bool present = false; int font = -1, hx = 0, hy = 0, vx = 0, vy = 0; PageSet pages = kAllPages; } cc;
  struct { bool present = false; int font = -1, x = 0, y = 0, w = 0, h = 0; } status;
  std::string error;                              // load(): first problem found

  bool load(const std::string& omsPath);
  int pageIndex(const std::string& name) const;
  int fontIndex(const std::string& name) const;
};

// action names of the 342 parameters (the original's first action table) -> index, or -1
int actionParam(const std::string& name);
int actionSpecial(const std::string& name);

}  // namespace oatmeal::gui
