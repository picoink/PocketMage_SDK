#include "fold_display.h"
#include "pm_fold.h"
#include "fold_utf8.h"
#include <cstring>
#include "FreeInkUIFont.h"
#include <algorithm>

namespace fold {
bool drawWritingGlyph(uint8_t *, int, int, int, bool, unsigned);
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
void Canvas::invertRect(int x, int y, int w, int h) {
  int left = std::max(0, x), top = std::max(0, y);
  int right = std::min<int64_t>(Width, int64_t(x) + w);
  int bottom = std::min<int64_t>(Height, int64_t(y) + h);
  if (w <= 0 || h <= 0 || left >= right || top >= bottom)
    return;
  int first = left / 8, last = (right - 1) / 8;
  uint8_t firstMask = 0xff >> (left % 8);
  uint8_t lastMask = 0xff << (7 - (right - 1) % 8);
  for (int row = top; row < bottom; ++row) {
    uint8_t* line = pixels_.data() + row * Stride;
    if (first == last) {
      line[first] ^= firstMask & lastMask;
    } else {
      line[first] ^= firstMask;
      for (int col = first + 1; col < last; ++col)
        line[col] ^= 0xff;
      line[last] ^= lastMask;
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
  int width = c < 128 ? glyph(char(c)).xAdvance : 24;
  return scale == PM_FONT_UI32 ? (width * 4 + 1) / 3 : width * scale;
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
// Expand a glyph row once, then blend its packed bytes into each scaled
// scanline. The display buffer can live in external RAM on the device.
template <typename Pixel>
static void drawGlyph(uint8_t *pixels, int x, int y, int width, int height, int scale, bool black,
                      Pixel on) {
  if (!width || !height)
    return;
  int offset = (x % 8 + 8) % 8;
  int byteX = (x - offset) / 8;
  int count = (offset + width * scale + 7) / 8;
  int left = std::max(0, -byteX), right = std::min(count, Stride - byteX);
  if (left >= right)
    return;
  // FontGlyph width is uint8_t and the public renderer supports up to 4x.
  uint8_t row[(7 + 255 * 4 + 7) / 8 + 1];
  unsigned dots = ((1u << scale) - 1) << (16 - scale);
  for (int srcY = 0; srcY < height; ++srcY) {
    int top = y + srcY * scale, bottom = std::min(Height, top + scale);
    if (top >= Height)
      break;
    if (bottom <= 0)
      continue;
    std::memset(row, 0, count + 1);
    int bit = offset;
    for (int col = 0; col < width; ++col, bit += scale) {
      if (!on(srcY, col))
        continue;
      unsigned mask = dots >> (bit & 7);
      row[bit / 8] |= mask >> 8;
      row[bit / 8 + 1] |= mask & 255;
    }
    for (int line = std::max(0, top); line < bottom; ++line) {
      auto *dest = pixels + line * Stride + (byteX + left);
      for (int i = left; i < right; ++i, ++dest)
        if (black)
          *dest |= row[i];
        else
          *dest &= ~row[i];
    }
  }
}
void Canvas::text(int x, int baseline, std::string_view text, int scale, bool black) {
  if (scale < 1 || (scale > 4 && scale != PM_FONT_UI32) || x < -Width || baseline < -Height || baseline > 2 * Height)
    return;
  for (size_t pos = 0; pos < text.size();) {
    uint32_t c;
    utf8::take(text, pos, c);
    if (x >= Width)
      break;
    const uint8_t *bits = c >= 128 ? hanGlyph(c) : nullptr;
    if ((scale == 1 && c >= 32 && c <= 126) ||
        ((scale == 2 || scale == 3 || scale == PM_FONT_UI32) && (bits || (c >= 32 && c <= 126)))) {
      unsigned count = word(fold_han24);
      unsigned id = bits ? (bits - (fold_han24 + 4 + 4 * count)) / 72 : count + c - 32;
      if (drawWritingGlyph(pixels_.data(), x, baseline, scale, black, id)) {
        x += advance(c, scale);
        continue;
      }
    }
    // A missing atlas glyph still uses the measured UI advance.
    int fallbackScale = scale == PM_FONT_UI32 ? 1 : scale;
    if (c >= 128) {
      drawGlyph(pixels_.data(), x, baseline - 21 * fallbackScale, 24, 24, fallbackScale, black,
                [&](int y, int col) {
                  return bits ? (bits[y * 3 + col / 8] & (128 >> (col % 8))) != 0
                              : ((y == 3 || y == 20) && col >= 3 && col <= 20) ||
                                    ((col == 3 || col == 20) && y >= 3 && y <= 20);
                });
      x += advance(c, scale);
      continue;
    }
    const auto &g = glyph(char(c));
    const auto *bitmap = kNotoSansFont.bitmap + g.bitmapOffset;
    drawGlyph(pixels_.data(), x + g.xOffset * fallbackScale, baseline + g.yOffset * fallbackScale, g.width,
              g.height, fallbackScale, black, [&](int row, int col) {
                int bit = row * g.width + col;
                return bitmap[bit / 8] & (0x80 >> (bit % 8));
              });
    x += advance(c, scale);
  }
}
} // namespace fold
