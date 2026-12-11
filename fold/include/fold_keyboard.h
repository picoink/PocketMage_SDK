#pragma once
#include "pm_fold.h"
#include <string>
#include <string_view>

namespace fold {
inline bool navigationKey(int key) {
  return (key >= PM_UP && key <= PM_DOC_END && key != PM_DELETE);
}

// Shared by the desktop simulator and the focused Mac serial keyboard.
inline int desktopShortcut(int key, bool command, bool control, bool shift) {
  if (navigationKey(key)) {
    if (command) {
      if (key == PM_LEFT) key = PM_HOME;
      else if (key == PM_RIGHT) key = PM_END;
      else if (key == PM_UP) key = PM_DOC_HOME;
      else if (key == PM_DOWN) key = PM_DOC_END;
    }
    if (control && key == PM_HOME) key = PM_DOC_HOME;
    if (control && key == PM_END) key = PM_DOC_END;
    return shift ? key | PM_EXTEND : key;
  }
  if (key > 0 && (key < 32 || key == PM_DELETE)) return key;
  if (!command && !control) return 0;
  switch (key) {
  case 'a': return PM_SELECT_ALL;
  case 'b': return shift ? PM_MARK : 0;
  case 'c': return PM_COPY;
  case 'x': return PM_CUT;
  case 'v': return PM_PASTE;
  case 'z': return shift ? PM_REDO : PM_UNDO;
  case 'y': return PM_REDO;
  case 'f': return PM_FIND;
  case 's': return PM_SAVE;
  case 'r': return PM_REFRESH;
  case 'l': return control ? PM_SIZE : 0;
  case 'o': return control ? PM_OUTLINE : 0;
  case 't': return control ? PM_CHECK : 0;
  case 'g': return control ? PM_IME_TOGGLE : 0;
  default: return 0;
  }
}

// STX always starts a new frame, even after disconnection mid-event. Hex leaves
// delimiters unambiguous inside UTF-8. ETX commits one complete event.
inline constexpr size_t MaxSerialText = 4096;
inline constexpr char HexDigits[] = "0123456789abcdef";
inline std::string serialKey(int key) {
  std::string frame("\x02K");
  for (int shift = 12; shift >= 0; shift -= 4)
    frame += HexDigits[(key >> shift) & 15];
  frame += '\x03';
  return frame;
}
inline std::string serialText(std::string_view text) {
  if (text.empty() || text.size() > MaxSerialText) return {};
  std::string frame("\x02T");
  frame.reserve(3 + 2 * text.size());
  for (unsigned char c : text) {
    frame += HexDigits[c >> 4];
    frame += HexDigits[c & 15];
  }
  frame += '\x03';
  return frame;
}
} // namespace fold
