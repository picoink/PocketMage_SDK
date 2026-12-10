#include "pm_fold.h"
// esp_elf_request supplies argc/argv on Xtensa; desktop modules use the
// identical entry trampoline. argv[0] carries the invocation record.
extern "C" __attribute__((visibility("default"))) int app_main(int argc, char **argv) {
    if (argc != 1 || !argv || !argv[0]) return -1;
    auto *call = reinterpret_cast<const pm_fold_call *>(argv[0]);
    if (!call->api || call->api->abi != PM_FOLD_ABI) return -1;
    return pm_fold_app(call);
}
