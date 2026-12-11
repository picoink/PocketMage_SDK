#include "fold_display.h"
#include "pm_fold.h"
#include <algorithm>
#include <cstring>
#include <memory>
#include <mutex>
#ifdef ESP_PLATFORM
#include "miniz.h"
#else
#include <zlib.h>
#endif

namespace fold {
extern "C" const uint8_t fold_writing72[], fold_small[];
namespace {
uint32_t number(const uint8_t *address) {
  uint32_t n;
  std::memcpy(&n, address, sizeof n);
  return n;
}
constexpr unsigned pageSize = 8, nativeBytes = 72 * 9;
struct Slot {
  unsigned tag = 0;
  uint8_t large[nativeBytes], medium[48 * 6], ui[32 * 4];
  bool uiReady = false;
};
struct Cache {
  std::mutex mutex;
  Slot slots[64]{};
  unsigned currentPage = ~0u;
  uint8_t page[nativeBytes * pageSize];
#ifdef ESP_PLATFORM
  tinfl_decompressor decoder;
#endif
  bool load(unsigned index) {
    if (index == currentPage)
      return true;
    unsigned total = number(fold_writing72);
    unsigned pages = number(fold_writing72 + 4);
    if (index >= pages)
      return false;
    auto offsets = fold_writing72 + 8;
    auto data = offsets + 4 * (pages + 1);
    unsigned start = number(offsets + 4 * index);
    size_t in = number(offsets + 4 * (index + 1)) - start;
    const size_t expected = nativeBytes * std::min(pageSize, total - index * pageSize);
    currentPage = ~0u;
#ifdef ESP_PLATFORM
    size_t out = expected;
    tinfl_init(&decoder);
    if (tinfl_decompress(&decoder, data + start, &in, page, page, &out,
                         TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF) !=
            TINFL_STATUS_DONE ||
        out != expected)
      return false;
#else
    uLongf out = expected;
    if (uncompress(page, &out, data + start, in) != Z_OK || out != expected)
      return false;
#endif
    currentPage = index;
    return true;
  }
};
// A 48px pixel covers 1.5 x 1.5 native pixels. Accumulate exact area weights
// over the four source pixels to preserve thin diagonals and enclosed counters.
void downsample(const uint8_t *source, uint8_t *dest) {
  std::memset(dest, 0, 48 * 6);
  for (int y = 0; y < 48; ++y) {
    int sy = y * 3 / 2, wy = 2 - (y & 1);
    for (int x = 0; x < 48; ++x) {
      int sx = x * 3 / 2, wx = 2 - (x & 1);
      auto bit = [&](int dx, int dy) {
        int col = sx + dx;
        return (source[(sy + dy) * 9 + col / 8] >> (7 - (col & 7))) & 1;
      };
      int area = wy * (wx * bit(0, 0) + (3 - wx) * bit(1, 0)) +
                 (3 - wy) * (wx * bit(0, 1) + (3 - wx) * bit(1, 1));
      if (area >= 4)
        dest[y * 6 + x / 8] |= 128 >> (x & 7);
    }
  }
}
// At 32 px, one destination pixel spans 9/4 native pixels in both directions.
void downsampleUi(const uint8_t* source, uint8_t* dest) {
  std::memset(dest, 0, 32 * 4);
  for (int y = 0; y < 32; ++y) {
    for (int x = 0; x < 32; ++x) {
      unsigned area = 0;
      for (int sy = y * 9 / 4; sy <= (y * 9 + 8) / 4; ++sy) {
        int wy = std::min((sy + 1) * 4, (y + 1) * 9) - std::max(sy * 4, y * 9);
        for (int sx = x * 9 / 4; sx <= (x * 9 + 8) / 4; ++sx) {
          int wx = std::min((sx + 1) * 4, (x + 1) * 9) - std::max(sx * 4, x * 9);
          if (source[sy * 9 + sx / 8] & (0x80 >> (sx % 8)))
            area += wx * wy;
        }
      }
      if (area >= 41) dest[y * 4 + x / 8] |= 0x80 >> (x % 8);
    }
  }
}
// Fold's 32 px UI and 24 px Latin glyphs come directly from the font outlines.
// Other 32 px glyphs use the complete writing atlas below.
const uint8_t* nativeSmall(unsigned id, int scale) {
  constexpr unsigned asciiCount = 95, asciiBytes = 24 * 3;
  const uint8_t* latin = fold_small + 4;
  if (scale == 1)
    return latin + (id - (number(fold_writing72) - asciiCount)) * asciiBytes;
  const uint8_t* ids = latin + asciiCount * asciiBytes;
  unsigned count = number(fold_small), lo = 0, hi = count;
  auto at = [ids](unsigned i) { return unsigned(ids[2*i]) | (unsigned(ids[2*i+1]) << 8); };
  while (lo < hi) {
    unsigned mid = lo + (hi - lo) / 2;
    if (at(mid) < id) lo = mid + 1;
    else hi = mid;
  }
  return lo < count && at(lo) == id ? ids + count * 2 + lo * 128 : nullptr;
}
void paintPacked(uint8_t* image, int x, int top, int side, const uint8_t* data, bool black) {
  int bytes = side / 8;
  int shift = (x % 8 + 8) % 8, first = (x - shift) / 8;
  for (int row = std::max(0, -top); row < std::min(side, Height - top); ++row) {
    auto *line = image + (top + row) * Stride;
    uint8_t carry = 0;
    for (int i = 0; i <= bytes; ++i) {
      uint8_t in = i < bytes ? data[row * bytes + i] : 0;
      uint8_t mask = carry | (in >> shift);
      carry = uint8_t(in << (8 - shift));
      int col = first + i;
      if (col < 0 || col >= Stride || !mask)
        continue;
      if (black)
        line[col] |= mask;
      else
        line[col] &= ~mask;
    }
  }
}
} // namespace
bool drawWritingGlyph(uint8_t *image, int x, int baseline, int scale, bool black, unsigned id) {
  if (scale == 1 || scale == PM_FONT_UI32) {
    if (auto data = nativeSmall(id, scale)) {
      int size = scale == 1 ? 24 : 32;
      paintPacked(image, x, baseline - size * 7 / 8, size, data, black);
      return true;
    }
  }
  static std::unique_ptr<Cache> cache(new (std::nothrow) Cache);
  if (!cache || id >= number(fold_writing72))
    return false;
  std::lock_guard<std::mutex> lock(cache->mutex);
  Slot &slot = cache->slots[id % 64];
  if (slot.tag != id + 1) {
    if (!cache->load(id / pageSize))
      return false;
    std::memcpy(slot.large, cache->page + nativeBytes * (id % pageSize), nativeBytes);
    downsample(slot.large, slot.medium);
    slot.tag = id + 1;
    slot.uiReady = false;
  }
  int side = scale == PM_FONT_UI32 ? 32 : 24 * scale;
  int top = baseline - side * 7 / 8;
  const uint8_t *data = scale == 3 ? slot.large : slot.medium;
  if (scale == PM_FONT_UI32) {
    if (!slot.uiReady) {
      downsampleUi(slot.large, slot.ui);
      slot.uiReady = true;
    }
    data = slot.ui;
  }
  paintPacked(image, x, top, side, data, black);
  return true;
}
} // namespace fold
