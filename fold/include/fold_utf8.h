#pragma once
#include <cstdint>
#include <string_view>

namespace fold::utf8 {
inline unsigned sequenceLength(unsigned char lead) {
  if (lead < 0x80)
    return 1;
  if (lead >= 0xc2 && lead <= 0xdf)
    return 2;
  if (lead >= 0xe0 && lead <= 0xef)
    return 3;
  if (lead >= 0xf0 && lead <= 0xf4)
    return 4;
  return 0;
}

// Consume one scalar. A malformed byte always advances, to allow safe rendering.
inline bool take(std::string_view s, size_t &pos, uint32_t &cp) {
  cp = 0xfffd;
  if (pos >= s.size())
    return false;
  const unsigned char lead = s[pos++];
  unsigned n = sequenceLength(lead);
  if (!n || s.size() - pos < n - 1)
    return false;
  if (n == 1) {
    cp = lead;
    return true;
  }
  uint32_t value = lead & (0x7f >> n);
  for (unsigned i = 0; i < n - 1; ++i) {
    unsigned char c = s[pos + i];
    if ((c & 0xc0) != 0x80)
      return false;
    value = (value << 6) | (c & 63);
  }
  if ((n == 3 && value < 0x800) || (n == 4 && value < 0x10000) ||
      (value >= 0xd800 && value <= 0xdfff) || value > 0x10ffff)
    return false;
  pos += n - 1;
  cp = value;
  return true;
}
inline bool valid(std::string_view text) {
  uint32_t cp;
  for (size_t pos = 0; pos < text.size();)
    if (!take(text, pos, cp))
      return false;
  return true;
}
inline size_t next(std::string_view s, size_t pos) {
  uint32_t cp;
  take(s, pos, cp);
  return pos;
}
inline size_t prev(std::string_view s, size_t pos) {
  if (!pos)
    return 0;
  --pos;
  while (pos && (static_cast<unsigned char>(s[pos]) & 0xc0) == 0x80)
    --pos;
  return pos;
}
} // namespace fold::utf8
