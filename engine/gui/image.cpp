// Oatmeal rebuild GUI — images (see image.h)
#include "image.h"
#include <png.h>
#include <cstdio>
#include <cstdlib>
#include "preset.h"   // readFile

namespace oatmeal::gui {

void Image::blit(const Image& src, int sx, int sy, int bw, int bh, int dx, int dy) {
  for (int y = 0; y < bh; y++) {
    const int ty = dy + y, fy = sy + y;
    if (ty < 0 || ty >= h || fy < 0 || fy >= src.h) continue;
    for (int x = 0; x < bw; x++) {
      const int tx = dx + x, fx = sx + x;
      if (tx < 0 || tx >= w || fx < 0 || fx >= src.w) continue;
      px[size_t(ty) * w + tx] = src.px[size_t(fy) * src.w + fx];
    }
  }
}

void Image::fill(int x, int y, int fw, int fh, uint32_t c) {
  for (int j = y; j < y + fh; j++)
    for (int i = x; i < x + fw; i++) set(i, j, c);
}

void Image::line(int x0, int y0, int x1, int y1, uint32_t c) {
  const int dx = std::abs(x1 - x0), dy = -std::abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
  int err = dx + dy;
  for (;;) {
    set(x0, y0, c);
    if (x0 == x1 && y0 == y1) break;
    const int e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
}

bool loadPng(const std::string& path, Image& out) {
  png_image im{};
  im.version = PNG_IMAGE_VERSION;
  const std::vector<uint8_t> file = readFile(path);   // (not _from_file: UTF-8 paths on Windows)
  if (file.empty() || !png_image_begin_read_from_memory(&im, file.data(), file.size())) return false;
  im.format = PNG_FORMAT_RGB;
  std::vector<uint8_t> buf(PNG_IMAGE_SIZE(im));
  if (!png_image_finish_read(&im, nullptr, buf.data(), 0, nullptr)) { png_image_free(&im); return false; }
  out = Image(int(im.width), int(im.height));
  for (size_t i = 0; i < out.px.size(); i++) out.px[i] = rgb(buf[3 * i], buf[3 * i + 1], buf[3 * i + 2]);
  return true;
}

bool savePng(const std::string& path, const Image& img) {
  png_image im{};
  im.version = PNG_IMAGE_VERSION;
  im.width = png_uint_32(img.w); im.height = png_uint_32(img.h); im.format = PNG_FORMAT_RGB;
  std::vector<uint8_t> buf(img.px.size() * 3);
  for (size_t i = 0; i < img.px.size(); i++) {
    buf[3 * i] = uint8_t(img.px[i] >> 16); buf[3 * i + 1] = uint8_t(img.px[i] >> 8); buf[3 * i + 2] = uint8_t(img.px[i]);
  }
  return png_image_write_to_file(&im, path.c_str(), 0, buf.data(), 0, nullptr) != 0;
}

}  // namespace oatmeal::gui
