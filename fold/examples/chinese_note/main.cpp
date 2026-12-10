#include "pm_fold.h"

namespace {
char note[512];
unsigned length;
bool saved;
} // namespace
int pm_fold_app(const pm_fold_call *call) {
  const auto &api = *call->api;
  switch (call->event) {
  case PM_FOLD_OPEN: {
    int n = api.read_file(api.context, "/应用便笺.txt", note, sizeof(note) - 1);
    length = n < 0 ? 0 : unsigned(n);
    note[length] = 0;
    api.set_text_focus(api.context, 1);
    break;
  }
  case PM_FOLD_TEXT:
    if (call->utf8_length < sizeof(note) - length) {
      for (unsigned i = 0; i < call->utf8_length; ++i)
        note[length++] = call->utf8[i];
      note[length] = 0;
      saved = false;
    }
    break;
  case PM_FOLD_KEY:
    if (call->key == PM_BACKSPACE && length) {
      do {
        --length;
      } while (length && (static_cast<unsigned char>(note[length]) & 0xc0) == 0x80);
      note[length] = 0;
      saved = false;
    }
    if (call->key == PM_SAVE)
      saved = api.write_file(api.context, "/应用便笺.txt", note, length) == int(length);
    break;
  case PM_FOLD_PAINT:
    api.text(api.context, 56, 90, "中文便笺", 2);
    api.text(api.context, 56, 220, note, 2);
    api.text(api.context, 56, api.height - 200, saved ? "已保存" : "Ctrl-S 保存", 1);
    break;
  }
  return 0;
}
