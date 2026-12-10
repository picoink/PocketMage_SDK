#include "fold_display.h"
#include "FreeInkUIFont.h"
#include <algorithm>

namespace fold {
using freeink::ui::kNotoSansFont;
static const freeink::ui::FontGlyph& glyph(char c) {
    return kNotoSansFont.glyphs[(c >= 32 && c <= 126 ? c : '?') - 32];
}
Canvas::Canvas() : pixels_(Stride * Height, 0) {}
void Canvas::clear() { std::fill(pixels_.begin(), pixels_.end(), 0); }
void Canvas::rect(int x, int y, int w, int h, bool black) {
    if (w <= 0 || h <= 0) return;
    const int right = std::min<int64_t>(Width, int64_t(x) + w);
    const int bottom = std::min<int64_t>(Height, int64_t(y) + h);
    for (int row = std::max(0, y); row < bottom; ++row) {
        for (int col = std::max(0, x); col < right; ++col) {
            auto &byte = pixels_[row * Stride + col / 8];
            uint8_t mask = 0x80u >> (col % 8);
            if (black) byte |= mask;
            else byte &= ~mask;
        }
    }
}
int Canvas::advance(char c, int scale) { return glyph(c).xAdvance * scale; }
int Canvas::measure(std::string_view text, int scale) {
    int width = 0;
    for (char c : text) width += advance(c, scale);
    return width;
}
void Canvas::text(int x, int baseline, std::string_view text, int scale, bool black) {
    if (scale < 1 || scale > 4 || x < -Width || baseline < -Height || baseline > 2 * Height) return;
    for (char c : text) {
        if (x >= Width) break;
        const auto &g = glyph(c);
        const auto *bitmap = kNotoSansFont.bitmap + g.bitmapOffset;
        for (int row = 0; row < g.height; ++row)
            for (int col = 0; col < g.width; ++col) {
                int bit = row * g.width + col;
                if (bitmap[bit / 8] & (0x80 >> (bit % 8)))
                    rect(x + (g.xOffset + col) * scale, baseline + (g.yOffset + row) * scale, scale, scale, black);
            }
        x += advance(c, scale);
    }
}
}
