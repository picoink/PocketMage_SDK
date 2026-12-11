// Single-screen Fold application ABI. All strings and service pointers are
// borrowed for one invocation. An app may retain its own state between events.
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define PM_FOLD_ABI 5
// Insets and status text use a 32 px face between regular scales 1 (24 px) and 2 (48 px).
enum { PM_FONT_UI32 = 32 };
enum pm_fold_event { PM_FOLD_OPEN, PM_FOLD_KEY, PM_FOLD_PAINT, PM_FOLD_CLOSE, PM_FOLD_TEXT };
enum pm_fold_key {
  PM_SIZE = 12, PM_FIND = 6, PM_OUTLINE = 15, PM_CHECK = 20, PM_REDO = 25, PM_UNDO = 26,
  PM_IME_TOGGLE = 7,
  PM_BACKSPACE = 8,
  PM_TAB = 9,
  PM_ENTER = 13,
  PM_REFRESH = 18,
  PM_SAVE = 19,
  PM_ESCAPE = 27,
  PM_UP = 256,
  PM_DOWN,
  PM_LEFT,
  PM_RIGHT,
  PM_DELETE,
  PM_HOME,
  PM_END,
  PM_PAGE_UP,
  PM_PAGE_DOWN,
  PM_DOC_HOME, PM_DOC_END, PM_MARK, PM_SELECT_ALL, PM_CUT, PM_COPY, PM_PASTE,
  PM_EXTEND = 0x400 // OR with a navigation key to extend the current selection.
};
typedef struct {
  uint32_t abi;
  int width, height;
  void *context;
  void (*text)(void *, int x, int baseline, const char *, int scale);
  void (*rect)(void *, int x, int y, int w, int h, int black);
  int (*read_file)(void *, const char *path, void *data, unsigned capacity);
  int (*write_file)(void *, const char *path, const void *data, unsigned length);
  int (*measure)(const char *text, unsigned length, int scale);
  void (*set_text_focus)(void *, int focused);
} pm_fold_api;
typedef struct {
  const pm_fold_api *api;
  const char *name, *path, *version, *author;
  int event, key;
  int result; // Written by the entry trampoline even on loaders that discard its return value.
  const char *utf8;
  unsigned utf8_length;
} pm_fold_call;
// Return zero to continue, one to exit to HOME, or a negative value on error.
int pm_fold_app(const pm_fold_call *call);
#ifdef __cplusplus
}
#endif
