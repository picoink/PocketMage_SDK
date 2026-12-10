#include "fold_display.h"
#include "fold_utf8.h"
#include <cstring>
#include "FreeInkUIFont.h"
#include <algorithm>

namespace fold {
using freeink::ui::kNotoSansFont;
static const freeink::ui::FontGlyph &glyph(char c) {
  return kNotoSansFont.glyphs[(c >= 32 && c <= 126 ? c : '?') - 32];
}
Canvas::Canvas() : pixels_(Stride * Height, 0) {
}
void Canvas::clear() {
  std::fill(pixels_.begin(), pixels_.end(), 0);
}
void Canvas::rect(int x, int y, int w, int h, bool black) {
  if (w <= 0 || h <= 0)
    return;
  const int right = std::min<int64_t>(Width, int64_t(x) + w);
  const int bottom = std::min<int64_t>(Height, int64_t(y) + h);
  const int top = std::max(0, y);
  if (top >= bottom)
    return;
  if (x <= 0 && right == Width) {
    std::memset(pixels_.data() + top * Stride, black ? 0xff : 0, (bottom - top) * Stride);
    return;
  }
  for (int row = top; row < bottom; ++row) {
    for (int col = std::max(0, x); col < right; ++col) {
      auto &byte = pixels_[row * Stride + col / 8];
      uint8_t mask = 0x80u >> (col % 8);
      if (black)
        byte |= mask;
      else
        byte &= ~mask;
    }
  }
}
extern "C" const uint8_t fold_han24[];
static uint32_t word(const uint8_t *p) {
  uint32_t v;
  std::memcpy(&v, p, 4);
  return v;
}
static const uint8_t *hanGlyph(uint32_t cp) {
  const size_t count = word(fold_han24);
  const auto *codes = fold_han24 + 4;
  size_t lo = 0, hi = count;
  while (lo < hi) {
    size_t mid = (lo + hi) / 2;
    if (word(codes + 4 * mid) < cp)
      lo = mid + 1;
    else
      hi = mid;
  }
  if (lo == count || word(codes + 4 * lo) != cp)
    return nullptr;
  return codes + 4 * count + 72 * lo;
}
int Canvas::advance(uint32_t c, int scale) {
  return (c < 128 ? glyph(char(c)).xAdvance : 24) * scale;
}
int Canvas::measure(std::string_view text, int scale) {
  int width = 0;
  for (size_t pos = 0; pos < text.size();) {
    uint32_t c;
    utf8::take(text, pos, c);
    width += advance(c, scale);
  }
  return width;
}
void Canvas::text(int x, int baseline, std::string_view text, int scale, bool black) {
  if (scale < 1 || scale > 4 || x < -Width || baseline < -Height || baseline > 2 * Height)
    return;
  for (size_t pos = 0; pos < text.size();) {
    uint32_t c;
    utf8::take(text, pos, c);
    if (x >= Width)
      break;
    if (c >= 128) {
      const auto *bits = hanGlyph(c);
      for (int y = 0; y < 24; ++y)
        for (int col = 0; col < 24; ++col) {
          bool on = bits ? (bits[y * 3 + col / 8] & (128 >> (col % 8)))
                         : ((y == 3 || y == 20) && col >= 3 && col <= 20) ||
                               ((col == 3 || col == 20) && y >= 3 && y <= 20);
          if (on)
            rect(x + col * scale, baseline + (y - 21) * scale, scale, scale, black);
        }
      x += 24 * scale;
      continue;
    }
    const auto &g = glyph(char(c));
    const auto *bitmap = kNotoSansFont.bitmap + g.bitmapOffset;
    for (int row = 0; row < g.height; ++row)
      for (int col = 0; col < g.width; ++col) {
        int bit = row * g.width + col;
        if (bitmap[bit / 8] & (0x80 >> (bit % 8)))
          rect(x + (g.xOffset + col) * scale, baseline + (g.yOffset + row) * scale, scale, scale,
               black);
      }
    x += advance(c, scale);
  }
}
} // namespace fold
