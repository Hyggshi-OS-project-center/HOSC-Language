/* yield(), sleep(ms) and wait_all(). The switch happens after the call returns. */
#include "hvm_api.h"

bool lib_yield(HVM* vm, int argc, const HValue* argv, HValue* out) {
    (void)argc; (void)argv;
    vm->switch_requested = true;
    *out = hvm_value_nil();
    return true;
}

bool lib_sleep(HVM* vm, int argc, const HValue* argv, HValue* out) {
    double ms;
    (void)argc;
    if (argv[0].tag == HVAL_INT) ms = (double)argv[0].as.integer;
    else if (argv[0].tag == HVAL_FLOAT) ms = argv[0].as.floating;
    else { hvm_set_error(vm, "sleep: expected milliseconds"); return false; }
    if (!(ms >= 0 && ms <= 86400000.0)) { hvm_set_error(vm, "sleep: use 0 to 86400000 ms"); return false; }
    hvm_sleep(vm, ms);
    *out = hvm_value_nil();
    return true;
}

bool lib_wait_all(HVM* vm, int argc, const HValue* argv, HValue* out) {
    (void)argc; (void)argv;
    if (!vm->task.is_main) { hvm_set_error(vm, "only main and functions it calls can use wait_all"); return false; }
    vm->task.wait_all = true;
    vm->switch_requested = true;
    *out = hvm_value_nil();
    return true;
}
