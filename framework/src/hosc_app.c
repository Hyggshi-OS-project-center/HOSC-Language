/* App mode: full HOSC language (compiler + HVM) with immediate-mode gui.* functions. */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#include <time.h>
#else
#include <windows.h>
#endif
#include <stdio.h>
#include <string.h>

#include "hosc_builtins.h"
#include "hosc_compiler_api.h"
#include "hosc_runtime.h"
#include "hvm_api.h"

int hosc_app_run(const char* path, const char* base_dir);

#define FRAME_MS 16

static struct {
    bool open, running, mouse_down, clicked;
    int mouse_x, mouse_y, key, width, height;
} g_ui;

static const char* as_string(HValue v) {
    if (v.tag != HVAL_OBJ || !v.as.object || v.as.object->kind != HOBJ_STRING) return NULL;
    return ((HStringObject*)v.as.object)->chars;
}

/* Reads `count` integer arguments. */
static bool ints(HVM* vm, const HValue* argv, int* out, int count) {
    int i;
    for (i = 0; i < count; ++i) {
        if (argv[i].tag == HVAL_INT) out[i] = (int)argv[i].as.integer;
        else if (argv[i].tag == HVAL_FLOAT && argv[i].as.floating > -1e9 && argv[i].as.floating < 1e9)
            out[i] = (int)argv[i].as.floating;
        else { hvm_set_error(vm, "gui: expected a number"); return false; }
    }
    return true;
}

/* A color is an array [r, g, b]. */
static bool color(HVM* vm, HValue v, int* rgb) {
    HArrayObject* a;
    int i;
    if (v.tag != HVAL_OBJ || !v.as.object || v.as.object->kind != HOBJ_ARRAY ||
        (a = (HArrayObject*)v.as.object)->count != 3 || !ints(vm, a->items, rgb, 3)) {
        hvm_set_error(vm, "gui: a color must be [r, g, b]");
        return false;
    }
    for (i = 0; i < 3; ++i) rgb[i] = rgb[i] < 0 ? 0 : rgb[i] > 255 ? 255 : rgb[i];
    return true;
}

#define NATIVE(name) static bool name(HVM* vm, int argc, const HValue* argv, HValue* out)
#define UNUSED() do { (void)vm; (void)argc; (void)argv; } while (0)

NATIVE(gui_open) {
    const char* title = as_string(argv[0]);
    int size[2];
    HOSCGUIWindowOptions options;
    (void)argc;
    if (!title) { hvm_set_error(vm, "gui.open: title must be a string"); return false; }
    if (!ints(vm, argv + 1, size, 2)) return false;
    memset(&options, 0, sizeof(options));
    options.title = title;
    options.width = g_ui.width = size[0];
    options.height = g_ui.height = size[1];
    options.center = true;
    options.resizable = true;
    g_ui.open = hosc_gui_create_window_ex(&options) && hosc_gui_backend() != HOSC_GUI_BACKEND_CONSOLE;
    g_ui.running = g_ui.open;
    if (!g_ui.open) fputs("gui.open: no display available\n", stderr);
    *out = hvm_value_bool(g_ui.open);
    return true;
}

/* Collects this frame's input; call once per loop iteration. */
NATIVE(gui_running) {
    HOSCGUIEvent event;
    UNUSED();
    g_ui.clicked = false;
    g_ui.key = 0;
    while (g_ui.running && hosc_gui_poll_event(&event)) {
        switch (event.type) {
            case HOSC_GUI_EVENT_QUIT: g_ui.running = false; break;
            case HOSC_GUI_EVENT_KEY_DOWN: g_ui.key = event.key_code; break;
            case HOSC_GUI_EVENT_MOUSE_MOVE:
                g_ui.mouse_x = event.mouse_x; g_ui.mouse_y = event.mouse_y; break;
            case HOSC_GUI_EVENT_MOUSE_DOWN:
            case HOSC_GUI_EVENT_MOUSE_UP:
                g_ui.mouse_x = event.mouse_x; g_ui.mouse_y = event.mouse_y;
                g_ui.mouse_down = event.type == HOSC_GUI_EVENT_MOUSE_DOWN;
                if (g_ui.mouse_down && event.mouse_button <= 1) g_ui.clicked = true;
                break;
            default: break;
        }
    }
    if (g_ui.running && !hosc_gui_is_running()) g_ui.running = false;
    *out = hvm_value_bool(g_ui.running);
    return true;
}

NATIVE(gui_clear) {
    int rgb[3];
    (void)argc;
    if (!color(vm, argv[0], rgb)) return false;
    hosc_gui_suspend_present(); /* draw off screen until gui.show() */
    /* Oversized so it still covers a window that was resized. */
    hosc_gui_draw_rect(0, 0, 8192, 8192, rgb[0], rgb[1], rgb[2], true);
    *out = hvm_value_nil();
    return true;
}

NATIVE(gui_rect) {
    int r[4], rgb[3];
    (void)argc;
    if (!ints(vm, argv, r, 4) || !color(vm, argv[4], rgb)) return false;
    hosc_gui_draw_rect(r[0], r[1], r[2], r[3], rgb[0], rgb[1], rgb[2], true);
    *out = hvm_value_nil();
    return true;
}

NATIVE(gui_label) {
    int p[2], rgb[3];
    char number[64];
    const char* text = as_string(argv[2]);
    (void)argc;
    if (argv[2].tag == HVAL_INT) { snprintf(number, sizeof(number), "%lld", (long long)argv[2].as.integer); text = number; }
    if (argv[2].tag == HVAL_FLOAT) { snprintf(number, sizeof(number), "%g", argv[2].as.floating); text = number; }
    if (!text) { hvm_set_error(vm, "gui.label: expected a string or number"); return false; }
    if (!ints(vm, argv, p, 2) || !color(vm, argv[3], rgb)) return false;
    hosc_gui_draw_text_styled(p[0], p[1], text, 16, rgb[0], rgb[1], rgb[2], false);
    *out = hvm_value_nil();
    return true;
}

/* Draws a button and returns true when it was clicked this frame. */
NATIVE(gui_button) {
    int r[4];
    const char* text = as_string(argv[4]);
    bool hover;
    (void)argc;
    if (!ints(vm, argv, r, 4)) return false;
    if (!text) { hvm_set_error(vm, "gui.button: label must be a string"); return false; }
    hover = g_ui.mouse_x >= r[0] && g_ui.mouse_x < r[0] + r[2] &&
            g_ui.mouse_y >= r[1] && g_ui.mouse_y < r[1] + r[3];
    hosc_gui_draw_rect(r[0], r[1], r[2], r[3], hover ? 96 : 64, hover ? 132 : 100, hover ? 220 : 180, true);
    hosc_gui_draw_text_styled(r[0] + 10, r[1] + (r[3] - 16) / 2, text, 16, 255, 255, 255, false);
    *out = hvm_value_bool(hover && g_ui.clicked);
    return true;
}

NATIVE(gui_image) {
    int r[4];
    const char* file = as_string(argv[4]);
    (void)argc;
    if (!ints(vm, argv, r, 4)) return false;
    if (!file) { hvm_set_error(vm, "gui.image: path must be a string"); return false; }
    hosc_gui_draw_image(r[0], r[1], r[2], r[3], file);
    *out = hvm_value_nil();
    return true;
}

NATIVE(gui_show) {
    (void)argc; (void)argv;
    hosc_gui_resume_present();
    hosc_gui_flush();
    hvm_sleep(vm, FRAME_MS); /* other tasks run while the frame waits */
    *out = hvm_value_nil();
    return true;
}

NATIVE(gui_width) {
    UNUSED();
    hosc_gui_window_size(&g_ui.width, &g_ui.height);
    *out = hvm_value_int(g_ui.width);
    return true;
}

NATIVE(gui_height) {
    UNUSED();
    hosc_gui_window_size(&g_ui.width, &g_ui.height);
    *out = hvm_value_int(g_ui.height);
    return true;
}

NATIVE(gui_close) { UNUSED(); g_ui.running = false; *out = hvm_value_nil(); return true; }
NATIVE(gui_mouse_x) { UNUSED(); *out = hvm_value_int(g_ui.mouse_x); return true; }
NATIVE(gui_mouse_y) { UNUSED(); *out = hvm_value_int(g_ui.mouse_y); return true; }
NATIVE(gui_mouse_down) { UNUSED(); *out = hvm_value_bool(g_ui.mouse_down); return true; }
NATIVE(gui_key) { UNUSED(); *out = hvm_value_int(g_ui.key); return true; }

int hosc_app_run(const char* path, const char* base_dir) {
#define GUI_ENTRY(name, fn, arity) {name, arity, fn},
    static const struct { const char* name; int arity; HNativeFn fn; } natives[] = {
        HOSC_GUI_LIBRARY(GUI_ENTRY)
    };
#undef GUI_ENTRY
    HoscCompileResult result = hosc_compile_file(path, NULL);
    HVMConfig config = { true, false, 0, 0 };
    HVM* vm;
    size_t i;
    int code = 1;

    hosc_diag_bag_print(result.diagnostics, stderr);
    if (!result.success) { hosc_compile_result_free(&result); return 1; }

    vm = hvm_create(&config);
    if (vm) {
        hosc_runtime_set_base_dir(base_dir);
        for (i = 0; i < sizeof(natives) / sizeof(natives[0]); ++i)
            hvm_register_native(vm, natives[i].name, natives[i].arity, natives[i].fn);
        hvm_register_file_natives(vm);
        code = hvm_execute(vm, result.bytecode);
        if (code != 0) fprintf(stderr, "runtime error: %s\n", hvm_last_error(vm));
        hvm_destroy(vm);
    }
    hosc_compile_result_free(&result);
    hosc_gui_shutdown();
    return code;
}
