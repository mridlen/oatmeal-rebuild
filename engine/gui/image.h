// Oatmeal rebuild GUI — RGB images (0x00RRGGBB per pixel), PNG load/save (libpng). Skins are opaque: the original
// throws the alpha channel away.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace oatmeal::gui {

struct Image {
  int w = 0, h = 0;
  std::vector<uint32_t> px;
  Image() = default;
  Image(int w_, int h_, uint32_t fill = 0) : w(w_), h(h_), px(size_t(w_) * h_, fill) {}
  bool empty() const { return px.empty(); }
  uint32_t at(int x, int y) const { return (x < 0 || y < 0 || x >= w || y >= h) ? 0 : px[size_t(y) * w + x]; }
  void set(int x, int y, uint32_t c) { if (x >= 0 && y >= 0 && x < w && y < h) px[size_t(y) * w + x] = c; }
  // copy a w x h rectangle of src at (sx, sy) to (dx, dy), clipped
  void blit(const Image& src, int sx, int sy, int bw, int bh, int dx, int dy);
  void fill(int x, int y, int fw, int fh, uint32_t c);
  void line(int x0, int y0, int x1, int y1, uint32_t c);
};

inline uint32_t rgb(int r, int g, int b) { return uint32_t((r & 255) << 16 | (g & 255) << 8 | (b & 255)); }

bool loadPng(const std::string& path, Image& out);
bool savePng(const std::string& path, const Image& img);

}  // namespace oatmeal::gui
