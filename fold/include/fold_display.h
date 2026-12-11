#pragma once
#include <cstdint>
#include <string_view>
#include <vector>
namespace fold {
inline constexpr int Width = 1448, Height = 1072, Stride = Width / 8;
class Canvas {
public:
  Canvas();
  void clear();
  void rect(int x, int y, int w, int h, bool black = true);
  void invertRect(int x, int y, int w, int h);
  void text(int x, int baseline, std::string_view text, int scale = 1, bool black = true);
  static int advance(uint32_t c, int scale = 1);
  static int measure(std::string_view text, int scale = 1);
  const uint8_t *data() const {
    return pixels_.data();
  }

private:
  std::vector<uint8_t> pixels_;
};
} // namespace fold
