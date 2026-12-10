#include "pm_fold.h"
// esp_elf_request supplies argc/argv on Xtensa; desktop modules use the
// identical entry trampoline. argv[0] carries the invocation record.
extern "C" __attribute__((visibility("default"))) int app_main(int argc, char **argv) {
  if (argc != 1 || !argv || !argv[0])
    return -1;
  auto *call = reinterpret_cast<pm_fold_call *>(argv[0]);
  call->result = -1;
  if (call->api && call->api->abi == PM_FOLD_APP_ABI)
    call->result = pm_fold_app(call);
  return call->result;
}
