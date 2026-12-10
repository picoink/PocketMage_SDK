#include "pm_fold.h"
int pm_fold_app(const pm_fold_call *call) {
  if (call->event == PM_FOLD_PAINT) {
    call->api->text(call->api->context, 64, 108, call->name, 2);
    call->api->text(call->api->context, 64, 236, "Press a key to return / 按键返回", 2);
  }
  return call->event == PM_FOLD_KEY;
}
