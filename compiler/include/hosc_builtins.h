/*
 * The one list of native functions. The parser, type checker and VM all expand
 * these macros, so a new function is added here and implemented once.
 * X(name in HOSC, C function, number of arguments)
 */
#ifndef HOSC_BUILTINS_H
#define HOSC_BUILTINS_H

#include <string.h>

/* Always available (vm/src/native). */
#define HOSC_LIBRARY(X) \
    X("len", lib_len, 1) X("push", lib_push, 2) X("pop", lib_pop, 1) \
    X("has", lib_has, 2) X("keys", lib_keys, 1) X("remove", lib_remove, 2) \
    X("str", lib_str, 1) X("int", lib_int, 1) X("float", lib_float, 1) \
    X("substr", lib_substr, 3) X("find", lib_find, 2) X("split", lib_split, 2) \
    X("join", lib_join, 2) X("replace", lib_replace, 3) X("upper", lib_upper, 1) \
    X("lower", lib_lower, 1) X("trim", lib_trim, 1) X("abs", lib_abs, 1) \
    X("bytes_of_string", lib_bytes_of_string, 1) \
    X("min", lib_min, 2) X("max", lib_max, 2) X("floor", lib_floor, 1) \
    X("ceil", lib_ceil, 1) X("round", lib_round, 1) X("sqrt", lib_sqrt, 1) \
    X("pow", lib_pow, 2) X("random", lib_random, 0) X("random_int", lib_random_int, 2) \
    X("input", lib_input, 1) \
    X("json.parse", lib_json_parse, 1) X("json.stringify", lib_json_stringify, 1) \
    X("yield", lib_yield, 0) X("sleep", lib_sleep, 1) X("wait_all", lib_wait_all, 0)

/* Files: registered only by hosts that trust the script. */
#define HOSC_FILE_LIBRARY(X) \
    X("read_file", lib_read_file, 1) X("write_file", lib_write_file, 2) \
    X("file_exists", lib_file_exists, 1) \
    X("read_bytes", lib_read_bytes, 1) X("write_bytes", lib_write_bytes, 2)

/* Network: registered only by hosts that grant network access. */
#define HOSC_NETWORK_LIBRARY(X) \
    X("http.get", lib_http_get, 1) X("http.post", lib_http_post, 3)

/* Provided by hosc_framework (framework/src/hosc_app.c). */
#define HOSC_GUI_LIBRARY(X) \
    X("gui.open", gui_open, 3) X("gui.running", gui_running, 0) X("gui.clear", gui_clear, 1) \
    X("gui.rect", gui_rect, 5) X("gui.label", gui_label, 4) X("gui.button", gui_button, 5) \
    X("gui.image", gui_image, 5) X("gui.show", gui_show, 0) X("gui.close", gui_close, 0) \
    X("gui.mouse_x", gui_mouse_x, 0) X("gui.mouse_y", gui_mouse_y, 0) \
    X("gui.mouse_down", gui_mouse_down, 0) X("gui.key", gui_key, 0) \
    X("gui.width", gui_width, 0) X("gui.height", gui_height, 0)

typedef struct HoscBuiltin {
    const char* name;
    int arity;
} HoscBuiltin;

static inline const HoscBuiltin* hosc_builtins(size_t* count) {
#define HOSC_ENTRY(name, fn, arity) {name, arity},
    static const HoscBuiltin table[] = {
        HOSC_LIBRARY(HOSC_ENTRY) HOSC_FILE_LIBRARY(HOSC_ENTRY) HOSC_NETWORK_LIBRARY(HOSC_ENTRY) HOSC_GUI_LIBRARY(HOSC_ENTRY)
    };
#undef HOSC_ENTRY
    *count = sizeof(table) / sizeof(table[0]);
    return table;
}

/* -1 when the name is not a library function. */
static inline int hosc_builtin_arity(const char* name) {
    size_t i, count;
    const HoscBuiltin* table = hosc_builtins(&count);
    for (i = 0; i < count; ++i) {
        if (strcmp(table[i].name, name) == 0) return table[i].arity;
    }
    return -1;
}

#endif
