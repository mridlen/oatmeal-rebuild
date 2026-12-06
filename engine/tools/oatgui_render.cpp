// oatgui_render SKIN.oms BANK PROG OUT.png [PAGE] — draws one page of the GUI for a program (offline check of the
// skin loader and editor drawing)
#include <cstdio>
#include <cstdlib>
#include "../gui/editor.h"
#include "../src/synth.h"
using namespace oatmeal;

struct Model : gui::EditorModel {
  Synth& s;
  explicit Model(Synth& s_) : s(s_) {}
  const uint8_t* programData() const override { return s.patch().data(); }
  float param(int i) const override { return s.getParameter(i); }
  std::string paramText(int i, float v) const override { return s.paramText(i, v); }
  void beginEdit(int) override {}
  void setParam(int i, float v) override { s.setParameter(i, v); }
  void endEdit(int) override {}
  int program() const override { return s.program(); }
  std::string programName(int i) const override { return s.bank()[i].name(); }
  void special(int) override {}
  void setTable(int off, const float* v, int n) override { s.setTable(off, v, n); }
  int generation() const override { return s.generation(); }
};

int main(int argc, char** argv) {
  if (argc < 5) { fprintf(stderr, "usage: oatgui_render SKIN.oms BANK PROG OUT.png [PAGE]\n"); return 2; }
  gui::Skin skin;
  if (!skin.load(argv[1])) { fprintf(stderr, "skin: %s\n", skin.error.c_str()); return 1; }
  if (!skin.error.empty()) fprintf(stderr, "skin warning: %s\n", skin.error.c_str());
  printf("skin %dx%d, %zu images, %zu pages, %zu fonts, %zu controls, %zu placements\n", skin.w, skin.h, skin.images.size(),
         skin.pageNames.size(), skin.fonts.size(), skin.controls.size(), skin.placements.size());
  int unresolved = 0;
  for (auto& p : skin.placements) if (p.param < 0 && p.special < 0 && p.targetPage < 0) { if (unresolved++ < 10) printf("  unresolved action '%s'\n", p.action.c_str()); }
  Synth s;
  const auto f = readFile(argv[2]);
  if (!f.empty()) s.loadChunk(f.data(), f.size());
  s.setProgram(atoi(argv[3]));
  Model m(s);
  gui::Editor ed(skin, m);
  if (argc > 5) ed.setPage(skin.pageIndex(argv[5]));
  gui::Image fb;
  ed.render(fb);
  return gui::savePng(argv[4], fb) ? 0 : 1;
}
