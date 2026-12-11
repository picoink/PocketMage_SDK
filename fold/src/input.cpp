#include "fold_input.h"
#include "fold_utf8.h"
#include "fold_keyboard.h"
namespace fold {
static int hexValue(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
}
void SerialInput::finishFrame() {
  if (invalidFrame_ || frame_.empty()) return;
  if (frame_[0] == 'K' && frame_.size() == 5) {
    int key = 0;
    for (size_t i = 1; i < 5; ++i) {
      int h = hexValue(frame_[i]);
      if (h < 0) return;
      key = (key << 4) | h;
    }
    if ((key > 0 && key <= 126) || (key >= PM_UP && key <= PM_PASTE) ||
        ((key & PM_EXTEND) && navigationKey(key ^ PM_EXTEND)))
      sink_(key);
  } else if (frame_[0] == 'T' && frame_.size() > 1 && frame_.size() % 2 && text_) {
    size_t out = 0;
    for (size_t i = 1; i < frame_.size(); i += 2) {
      int hi = hexValue(frame_[i]), lo = hexValue(frame_[i + 1]);
      if (hi < 0 || lo < 0) return;
      frame_[out++] = char((hi << 4) | lo);
    }
    std::string_view text(frame_.data(), out);
    if (utf8::valid(text)) text_(text);
  }
}
void SerialInput::poll(uint64_t now) {
  if (framed_ && !invalidFrame_ && now - last_ >= 2000) {
    invalidFrame_ = true;
    frame_.clear();
  }
  if ((!escape_.empty() || discard_csi_) && now - last_ >= 75) {
    if (escape_ == "\x1b")
      sink_(PM_ESCAPE);
    escape_.clear();
    discard_csi_ = false;
  }
}
void SerialInput::byte(unsigned char c, uint64_t now) {
  poll(now);
  last_ = now;
  if (c == 2) {
    framed_ = true;
    invalidFrame_ = previous_cr_ = discard_csi_ = false;
    frame_.clear();
    escape_.clear();
    pending_.clear();
    return;
  }
  if (framed_) {
    if (c == 3) {
      framed_ = false;
      finishFrame();
      frame_.clear();
    } else if (!invalidFrame_ && frame_.size() < 1 + 2 * MaxSerialText) {
      frame_ += char(c);
    } else {
      invalidFrame_ = true;
    }
    return;
  }
  bool crlf = previous_cr_ && c == '\n';
  previous_cr_ = c == '\r';
  if (crlf)
    return;
  if (discard_csi_) {
    if (c >= 0x40 && c <= 0x7e)
      discard_csi_ = false;
    return;
  }
  if (escape_ == "\x1b" && c != '[' && c != 'O') {
    sink_(PM_ESCAPE);
    escape_.clear();
  }
  if (!escape_.empty()) {
    escape_ += static_cast<char>(c);
    if (escape_.size() == 2)
      return;
    if (c < 0x40 || c > 0x7e) {
      if (escape_.size() >= 16) {
        discard_csi_ = true;
        escape_.clear();
      }
      return;
    }
    int key = 0;
    switch (c) {
    case 'A':
      key = PM_UP;
      break;
    case 'B':
      key = PM_DOWN;
      break;
    case 'C':
      key = PM_RIGHT;
      break;
    case 'D':
      key = PM_LEFT;
      break;
    case 'H':
      key = PM_HOME;
      break;
    case 'F':
      key = PM_END;
      break;
    case '~':
      if (escape_ == "\x1b[3~")
        key = PM_DELETE;
      if (escape_ == "\x1b[5~")
        key = PM_PAGE_UP;
      if (escape_ == "\x1b[6~")
        key = PM_PAGE_DOWN;
      break;
    }
    if (escape_ == "\x1b[5;2~") key = PM_PAGE_UP;
    if (escape_ == "\x1b[6;2~") key = PM_PAGE_DOWN;
    if (navigationKey(key) && escape_.find(";2") != std::string::npos)
      key |= PM_EXTEND;
    escape_.clear();
    if (key)
      sink_(key);
    return;
  }
  if (!pending_.empty()) {
    if ((c & 0xc0) == 0x80) {
      pending_ += char(c);
      if (pending_.size() == utf8::sequenceLength(pending_.front())) {
        if (text_ && utf8::valid(pending_))
          text_(pending_);
        pending_.clear();
      }
      return;
    }
    pending_.clear();
  }
  if (c >= 128) {
    if (utf8::sequenceLength(c) > 1)
      pending_ += char(c);
    return;
  }
  if (c == 27)
    escape_ = "\x1b";
  else if (c == '\n' || c == '\r')
    sink_(PM_ENTER);
  else if (c == 127 || c == 8)
    sink_(PM_BACKSPACE);
  else if ((c >= 32 && c <= 126) || c == PM_SAVE || c == PM_REFRESH || c == PM_TAB ||
           c == PM_IME_TOGGLE || c == PM_SIZE || c == PM_FIND || c == PM_OUTLINE || c == PM_CHECK ||
           c == PM_REDO || c == PM_UNDO)
    sink_(c);
}
} // namespace fold
