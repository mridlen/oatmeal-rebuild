// Oatmeal rebuild GUI — the editor: draws a skin's pages with the current program and turns mouse input into
// parameter edits. Platform independent: it renders into an Image and is fed mouse events by a window backend
// (window_x11.cpp, window_win32.cpp). Talks to the synth only through EditorModel.
#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "image.h"
#include "skin.h"

namespace oatmeal::gui {

class EditorModel {
 public:
  virtual ~EditorModel() = default;
  virtual const uint8_t* programData() const = 0;          // live program data block (v38 layout)
  virtual float param(int index) const = 0;                // normalised
  virtual std::string paramText(int index, float v) const = 0;
  virtual void beginEdit(int index) = 0;
  virtual void setParam(int index, float v) = 0;
  virtual void endEdit(int index) = 0;
  virtual int program() const = 0;
  virtual std::string programName(int index) const = 0;
  virtual void special(int action) = 0;                    // Special (skin.h)
  virtual void setTable(int off, const float* v, int n) = 0;   // program data tables (waves, LFO shapes, curves)
  virtual int generation() const { return 0; }             // changes when the program data is replaced (program change, load)
  virtual std::string message() const { return ""; }       // transient status text from the host side ("" = none)
};

enum Mods { kShift = 1, kCtrl = 2 };

class Editor {
 public:
  Editor(const Skin& skin, EditorModel& model) : skin_(skin), model_(model) {}
  int width() const { return skin_.w; }
  int height() const { return skin_.h; }
  void render(Image& fb);                                  // full redraw (fb resized to the skin size)
  void mouseDown(int x, int y, int button, int mods);      // button 1 left, 3 right
  void mouseMove(int x, int y, int mods);
  void mouseUp(int x, int y, int button, int mods);
  void wheel(int x, int y, int steps, int mods);
  void mouseLeave() { hover_ = -1; hoverBox_ = 0; hoverTable_ = -1; }
  int page() const { return page_; }
  void setPage(int p) { if (p >= 0 && p < int(skin_.pageNames.size())) page_ = p; }

 private:
  bool visible(PageSet s) const { return page_ < 64 && (s >> page_ & 1); }
  int hit(int x, int y) const;                             // topmost placement under (x, y), or -1
  void drawText(Image& fb, int font, int x, int y, const std::string& s, int maxW) const;
  int textWidth(int font, const std::string& s) const;
  void drawCurve(Image& fb, const Box& b, const float* v) const;
  void drawTable(Image& fb, const Box& b, const float* v, bool lfo) const;
  void drawXY(Image& fb) const;
  std::string statusText() const;
  float knobValue(const Placement& p) const;
  void dragTo(int x, int y, int mods);
  void xyTo(int x, int y);

  // drawable tables: 0 velocity curve, 1 aftertouch curve, 2/3 waveform 1/2, 4/5 LFO shape 1/2
  struct TableInfo { const Box* box; int off, n; float lo, hi; bool wrap; };
  TableInfo tableInfo(int t) const;
  int tableAt(int x, int y) const;
  const float* tableData(int t) const;                     // edit buffer if active, else program data
  void beginTableEdit(int t);
  void drawPoint(int x, int y, bool first);
  void applyTable();
  void openMenu(int t, int x, int y);
  void menuAction(int item);
  void drawMenu(Image& fb) const;

  struct TableEdit {
    int table = -1, generation = 0;
    std::vector<float> buf, undo, revert;
    int lastI = 0; float lastV = 0;
  } te_;
  bool drawing_ = false;
  int hoverTable_ = -1;
  struct Menu { bool open = false; int table = -1, x = 0, y = 0, hover = -1; std::vector<std::string> items; } menu_;
  static std::vector<float>& clipboard();
  const Skin& skin_;
  EditorModel& model_;
  int page_ = 0, hover_ = -1, hoverBox_ = 0;               // hoverBox_: 1 = xy pad
  int drag_ = -1, dragX_ = 0, dragY_ = 0, pressed_ = -1;
  float dragV_ = 0;
  bool xyDrag_ = false;
};

}  // namespace oatmeal::gui
