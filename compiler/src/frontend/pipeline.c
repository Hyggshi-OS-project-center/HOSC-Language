#include "hosc_compiler_api.h"
#include "parser.h"
#include "lexer.h"
#include "hosc_type_checker.h"


#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct StrBuf {
    char* data;
    size_t len;
    size_t cap;
} StrBuf;

typedef struct PathList {
    char** items;
    size_t count;
    size_t cap;
} PathList;

typedef struct HbcEmitter {
    HBytecode* bc;
    uint8_t* code;
    size_t code_len;
    size_t code_cap;
    ASTNode** functions;
    size_t function_count;
    size_t function_start;
    uint32_t* lines;  /* source line of each code byte */
    uint32_t line;    /* line of the statement being compiled */
} HbcEmitter;

typedef struct LoopContext LoopContext;

typedef struct FunctionContext {
    ASTNode* function;
    const char* names[256];
    uint16_t count;      /* names currently visible */
    uint16_t max_count;  /* slots the frame must reserve */
    LoopContext* loop; /* innermost loop or switch */
    int try_depth;
} FunctionContext;

struct LoopContext {
    LoopContext* parent;
    int is_switch;
    int try_depth;     /* try blocks open around the loop */
    size_t breaks[256];
    size_t break_count;
    size_t continues[256];
    size_t continue_count;
};

static char* hosc_read_file(const char* path, size_t* out_length) {
    FILE* file;
    long size;
    size_t read_count;
    char* buffer;

    file = fopen(path, "rb");
    if (!file) return NULL;

    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return NULL;
    }
    size = ftell(file);
    if (size < 0) {
        fclose(file);
        return NULL;
    }
    if (fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return NULL;
    }

    buffer = (char*)malloc((size_t)size + 1);
    if (!buffer) {
        fclose(file);
        return NULL;
    }

    read_count = fread(buffer, 1, (size_t)size, file);
    fclose(file);
    if (read_count != (size_t)size) {
        free(buffer);
        return NULL;
    }

    buffer[size] = '\0';
    if (out_length) *out_length = (size_t)size;
    return buffer;
}

static char* hosc_dup_cstr(const char* s) {
    size_t len;
    char* out;
    if (!s) return NULL;
    len = strlen(s);
    out = (char*)malloc(len + 1);
    if (!out) return NULL;
    memcpy(out, s, len + 1);
    return out;
}

static char* hosc_dup_range_len(const char* start, size_t len) {
    char* out = (char*)malloc(len + 1);
    if (!out) return NULL;
    memcpy(out, start, len);
    out[len] = '\0';
    return out;
}

static void sb_free(StrBuf* b) {
    if (!b) return;
    free(b->data);
    b->data = NULL;
    b->len = 0;
    b->cap = 0;
}

static int sb_append_n(StrBuf* b, const char* text, size_t len) {
    char* next;
    size_t new_cap;
    if (!b || !text) return 0;
    if (b->len + len + 1 > b->cap) {
        new_cap = b->cap == 0 ? 256 : b->cap;
        while (new_cap < b->len + len + 1) new_cap *= 2;
        next = (char*)realloc(b->data, new_cap);
        if (!next) return 0;
        b->data = next;
        b->cap = new_cap;
    }
    memcpy(b->data + b->len, text, len);
    b->len += len;
    b->data[b->len] = '\0';
    return 1;
}

static int sb_append(StrBuf* b, const char* text) {
    return sb_append_n(b, text, strlen(text));
}

static char* sb_steal(StrBuf* b) {
    char* out;
    if (!b) return NULL;
    if (!b->data) return hosc_dup_cstr("");
    out = b->data;
    b->data = NULL;
    b->len = 0;
    b->cap = 0;
    return out;
}

static void path_list_free(PathList* list) {
    size_t i;
    if (!list) return;
    for (i = 0; i < list->count; ++i) free(list->items[i]);
    free(list->items);
    list->items = NULL;
    list->count = 0;
    list->cap = 0;
}

static int path_list_contains(PathList* list, const char* path) {
    size_t i;
    if (!list || !path) return 0;
    for (i = 0; i < list->count; ++i) {
        if (strcmp(list->items[i], path) == 0) return 1;
    }
    return 0;
}

static int path_list_push(PathList* list, const char* path) {
    char** next;
    size_t new_cap;
    if (!list || !path) return 0;
    if (list->count == list->cap) {
        new_cap = list->cap == 0 ? 8 : list->cap * 2;
        next = (char**)realloc(list->items, new_cap * sizeof(char*));
        if (!next) return 0;
        list->items = next;
        list->cap = new_cap;
    }
    list->items[list->count] = hosc_dup_cstr(path);
    if (!list->items[list->count]) return 0;
    list->count++;
    return 1;
}

static void path_list_pop(PathList* list) {
    if (!list || list->count == 0) return;
    free(list->items[list->count - 1]);
    list->items[list->count - 1] = NULL;
    list->count--;
}

static int is_path_separator(char c) {
    return c == '/' || c == '\\';
}

static int is_absolute_path(const char* path) {
    if (!path || !path[0]) return 0;
    if (is_path_separator(path[0])) return 1;
    return isalpha((unsigned char)path[0]) && path[1] == ':';
}

static char* dirname_of(const char* path) {
    const char* end;
    if (!path) return hosc_dup_cstr(".");
    end = path + strlen(path);
    while (end > path && !is_path_separator(end[-1])) --end;
    if (end == path) return hosc_dup_cstr(".");
    return hosc_dup_range_len(path, (size_t)(end - path));
}

static char* join_path(const char* base, const char* child) {
    StrBuf b = {0};
    size_t base_len;
    if (!base || !child) return NULL;
    if (is_absolute_path(child)) return hosc_dup_cstr(child);
    base_len = strlen(base);
    if (!sb_append(&b, base)) goto fail;
    if (base_len > 0 && !is_path_separator(base[base_len - 1])) {
        /* A forward slash is accepted by both Windows and POSIX file APIs. */
        if (!sb_append(&b, "/")) goto fail;
    }
    if (!sb_append(&b, child)) goto fail;
    return sb_steal(&b);
fail:
    sb_free(&b);
    return NULL;
}

static char* module_to_path(const char* module, int quoted) {
    StrBuf b = {0};
    size_t i;
    if (!module) return NULL;
    for (i = 0; module[i]; ++i) {
        char c = module[i];
        if (!quoted && c == '.') c = '/';
        if (!sb_append_n(&b, &c, 1)) goto fail;
    }
    if (!quoted && !strstr(module, ".hosc")) {
        if (!sb_append(&b, ".hosc")) goto fail;
    }
    return sb_steal(&b);
fail:
    sb_free(&b);
    return NULL;
}

static int readable_file(const char* path) {
    FILE* file = path ? fopen(path, "rb") : NULL;
    if (!file) return 0;
    fclose(file);
    return 1;
}

/* Dotted imports first resolve beside the source, then through the configured
 * standard-library root. Quoted imports always remain source-relative. */
static char* resolve_module_path(const char* dir, const char* module_path, int quoted) {
    char* candidate = join_path(dir, module_path);
    const char* root;
    if (quoted || readable_file(candidate)) return candidate;
    free(candidate);
    root = getenv("HOSC_STDLIB_PATH");
    if (!root || !*root) root = HOSC_DEFAULT_STDLIB_DIR;
    candidate = join_path(root, module_path);
    if (readable_file(candidate)) return candidate;
    free(candidate);
    return join_path(dir, module_path);
}

static const char* skip_spaces(const char* p) {
    while (*p && isspace((unsigned char)*p)) ++p;
    return p;
}

static int starts_with_word(const char* p, const char* word) {
    size_t len = strlen(word);
    if (strncmp(p, word, len) != 0) return 0;
    return !isalnum((unsigned char)p[len]) && p[len] != '_';
}

static char* parse_import_line(const char* line, int* out_quoted) {
    const char* p = skip_spaces(line);
    const char* start;
    if (out_quoted) *out_quoted = 0;
    if (!starts_with_word(p, "import")) return NULL;
    p = skip_spaces(p + 6);
    if (*p == '"') {
        ++p;
        start = p;
        while (*p && *p != '"') ++p;
        if (*p != '"') return NULL;
        if (out_quoted) *out_quoted = 1;
        return hosc_dup_range_len(start, (size_t)(p - start));
    }
    start = p;
    while (*p && (isalnum((unsigned char)*p) || *p == '_' || *p == '.')) ++p;
    if (p == start) return NULL;
    return hosc_dup_range_len(start, (size_t)(p - start));
}

static char g_last_resolution_error[512];
static char g_last_resolution_file[512];
static int g_last_resolution_line = 1;

/* One entry per line of the merged source: which file and line it came from. */
typedef struct { uint16_t file; uint32_t line; } LineOrigin;
static LineOrigin* g_origins;
static size_t g_origin_count, g_origin_cap;
static char** g_origin_files;
static size_t g_origin_file_count;

static void origins_reset(void) {
    size_t i;
    for (i = 0; i < g_origin_file_count; ++i) free(g_origin_files[i]);
    free(g_origin_files);
    free(g_origins);
    g_origin_files = NULL;
    g_origins = NULL;
    g_origin_count = g_origin_cap = g_origin_file_count = 0;
}

static int origin_file(const char* path) {
    char** next;
    if (g_origin_file_count >= 0xffff) return 0;
    next = (char**)realloc(g_origin_files, (g_origin_file_count + 1) * sizeof(char*));
    if (!next) return 0;
    g_origin_files = next;
    g_origin_files[g_origin_file_count] = hosc_dup_cstr(path);
    return (int)g_origin_file_count++;
}

static void origin_line(int file, int line) {
    if (g_origin_count == g_origin_cap) {
        size_t cap = g_origin_cap ? g_origin_cap * 2 : 256;
        LineOrigin* next = (LineOrigin*)realloc(g_origins, cap * sizeof(LineOrigin));
        if (!next) return;
        g_origins = next;
        g_origin_cap = cap;
    }
    g_origins[g_origin_count].file = (uint16_t)file;
    g_origins[g_origin_count++].line = (uint32_t)line;
}

static void origins_apply(HoscCompileResult* result) {
    size_t i;
    HBytecode* bc = result->bytecode;
    for (i = 0; result->diagnostics && i < result->diagnostics->count; ++i) {
        HoscDiagnostic* d = &result->diagnostics->items[i];
        int line = d->span.line;
        if (line < 1 || (size_t)line > g_origin_count) continue;
        if (g_origins[line - 1].file != 0) {
            free(d->file_path);
            d->file_path = hosc_dup_cstr(g_origin_files[g_origins[line - 1].file]);
        }
        d->span.end_line += (int)g_origins[line - 1].line - line;
        d->span.line = (int)g_origins[line - 1].line;
    }
    if (!bc || !bc->lines || !g_origin_file_count) return;
    bc->line_files = (uint16_t*)calloc(bc->code_size ? bc->code_size : 1, sizeof(uint16_t));
    if (!bc->line_files) return;
    for (i = 0; i < bc->code_size; ++i) {
        uint32_t line = bc->lines[i];
        if (line >= 1 && line <= g_origin_count) {
            bc->line_files[i] = g_origins[line - 1].file;
            bc->lines[i] = g_origins[line - 1].line;
        }
    }
    bc->files = g_origin_files; /* ownership moves to the bytecode */
    bc->file_count = g_origin_file_count;
    g_origin_files = NULL;
    g_origin_file_count = 0;
}

static char* resolve_imports_recursive(const char* path, PathList* active, PathList* loaded, int is_entry) {
    size_t length = 0;
    char* source;
    char* dir = NULL;
    const char* cursor;
    StrBuf out = {0};
    int line_no = 1;
    int origin;

    if (path_list_contains(loaded, path)) return hosc_dup_cstr("");
    if (path_list_contains(active, path)) return NULL;
    if (!path_list_push(active, path)) return NULL;

    source = hosc_read_file(path, &length);
    if (!source) {
        if (g_last_resolution_error[0] == '\0') {
            snprintf(g_last_resolution_file, sizeof(g_last_resolution_file), "%s", path);
            g_last_resolution_line = 1;
            if (is_entry) {
                snprintf(g_last_resolution_error, sizeof(g_last_resolution_error),
                    "cannot open source file\n\nFile:\n%s\n\nReason:\nNo such file or directory", path);
            } else {
                snprintf(g_last_resolution_error, sizeof(g_last_resolution_error),
                    "cannot open imported file\n\nFile:\n%s\n\nReason:\nNo such file or directory", path);
            }
        }
        goto fail;
    }
    dir = dirname_of(path);
    if (!dir) goto fail;

    cursor = source;
    if (strncmp(cursor, "\xEF\xBB\xBF", 3) == 0) cursor += 3; /* UTF-8 BOM */
    origin = origin_file(path);
    while (*cursor) {
        const char* line_end = cursor;
        size_t line_len;
        int has_nl;
        char* line;
        char* module;
        int quoted = 0;

        while (*line_end && *line_end != '\n') ++line_end;
        line_len = (size_t)(line_end - cursor);
        has_nl = *line_end == '\n';
        line = hosc_dup_range_len(cursor, line_len);
        if (!line) goto fail;

        module = parse_import_line(line, &quoted);
        if (module) {
            char* module_path = module_to_path(module, quoted);
            char* full_path = module_path ? resolve_module_path(dir, module_path, quoted) : NULL;
            char* imported = full_path ? resolve_imports_recursive(full_path, active, loaded, 0) : NULL;
            if (!imported) {
                snprintf(g_last_resolution_file, sizeof(g_last_resolution_file), "%s", path);
                g_last_resolution_line = line_no;
                snprintf(g_last_resolution_error, sizeof(g_last_resolution_error),
                    "failed to resolve import\n\nmodule '%s' not found", module);
                free(module);
                free(module_path);
                free(full_path);
                free(line);
                goto fail;
            }
            free(module);
            free(module_path);
            free(full_path);
            free(line);
            /* The extra newline below is a line of its own if the module ended with one. */
            if (!*imported || imported[strlen(imported) - 1] == '\n') origin_line(origin, line_no);
            /* A module without a trailing newline must not merge with what follows. */
            if (!sb_append(&out, imported) || !sb_append_n(&out, "\n", 1)) {
                free(imported);
                goto fail;
            }
            free(imported);
        }
 else {
            const char* trimmed = skip_spaces(line);
            if (is_entry || !starts_with_word(trimmed, "package")) {
                if (has_nl || line_len) origin_line(origin, line_no);
                if (!sb_append_n(&out, line, line_len)) {
                    free(line);
                    goto fail;
                }
                if (has_nl && !sb_append_n(&out, "\n", 1)) {
                    free(line);
                    goto fail;
                }
            }
            free(line);
        }

        if (has_nl) line_no++;
        cursor = has_nl ? line_end + 1 : line_end;
    }

    if (!path_list_push(loaded, path)) goto fail;
    path_list_pop(active);
    free(dir);
    free(source);
    return sb_steal(&out);

fail:
    path_list_pop(active);
    free(dir);
    free(source);
    sb_free(&out);
    return NULL;
}

static char* resolve_imports_for_file(const char* path) {
    PathList active = {0};
    PathList loaded = {0};
    char* out;
    g_last_resolution_error[0] = '\0';
    g_last_resolution_file[0] = '\0';
    g_last_resolution_line = 1;
    origins_reset();

    out = resolve_imports_recursive(path, &active, &loaded, 1);
    path_list_free(&active);
    path_list_free(&loaded);
    return out;
}


static int emit_u8(HbcEmitter* e, uint8_t value) {
    uint8_t* next;
    size_t new_cap;
    if (e->code_len + 1 > e->code_cap) {
        new_cap = e->code_cap == 0 ? 64 : e->code_cap * 2;
        next = (uint8_t*)realloc(e->code, new_cap);
        if (!next) return 0;
        e->code = next;
        {
            uint32_t* lines = (uint32_t*)realloc(e->lines, new_cap * sizeof(uint32_t));
            if (!lines) return 0;
            e->lines = lines;
        }
        e->code_cap = new_cap;
    }
    e->lines[e->code_len] = e->line;
    e->code[e->code_len++] = value;
    return 1;
}

static int emit_op(HbcEmitter* e, HOpcode op) {
    return emit_u8(e, (uint8_t)op);
}

static int emit_u16(HbcEmitter* e, uint16_t value) {
    return emit_u8(e, (uint8_t)(value & 0xffu)) && emit_u8(e, (uint8_t)((value >> 8) & 0xffu));
}

static int emit_jump(HbcEmitter* e, HOpcode op, size_t* operand_offset) {
    if (!emit_op(e, op)) return 0;
    *operand_offset = e->code_len;
    return emit_u16(e, 0);
}

static int patch_jump(HbcEmitter* e, size_t operand_offset, size_t target) {
    size_t relative_target;
    if (target < e->function_start || operand_offset + 1 >= e->code_len) return 0;
    relative_target = target - e->function_start;
    if (relative_target > 0xffff) return 0;
    e->code[operand_offset] = (uint8_t)(relative_target & 0xffu);
    e->code[operand_offset + 1] = (uint8_t)((relative_target >> 8) & 0xffu);
    return 1;
}

static int add_string(HBytecode* bc, const char* text) {
    HBCString* next;
    size_t index = bc->string_count;
    next = (HBCString*)realloc(bc->strings, (index + 1) * sizeof(HBCString));
    if (!next) return -1;
    bc->strings = next;
    bc->strings[index].length = (uint32_t)strlen(text ? text : "");
    bc->strings[index].bytes = hosc_dup_cstr(text ? text : "");
    if (!bc->strings[index].bytes) return -1;
    bc->string_count++;
    return (int)index;
}

static int add_constant_string(HBytecode* bc, const char* text) {
    HBCConstant* next;
    int string_index = add_string(bc, text);
    size_t index = bc->constant_count;
    if (string_index < 0) return -1;
    next = (HBCConstant*)realloc(bc->constants, (index + 1) * sizeof(HBCConstant));
    if (!next) return -1;
    bc->constants = next;
    bc->constants[index].tag = HBC_CONST_STRING;
    bc->constants[index].as.string_index = (uint32_t)string_index;
    bc->constant_count++;
    return (int)index;
}

static int add_constant_int(HBytecode* bc, int64_t value) {
    HBCConstant* next;
    size_t index = bc->constant_count;
    next = (HBCConstant*)realloc(bc->constants, (index + 1) * sizeof(HBCConstant));
    if (!next) return -1;
    bc->constants = next;
    bc->constants[index].tag = HBC_CONST_INT;
    bc->constants[index].as.int_value = value;
    bc->constant_count++;
    return (int)index;
}

static int add_constant_float(HBytecode* bc, double value) {
    HBCConstant* next;
    size_t index = bc->constant_count;
    next = (HBCConstant*)realloc(bc->constants, (index + 1) * sizeof(HBCConstant));
    if (!next) return -1;
    bc->constants = next;
    bc->constants[index].tag = HBC_CONST_FLOAT;
    bc->constants[index].as.float_value = value;
    bc->constant_count++;
    return (int)index;
}

static int add_global(HBytecode* bc, const char* name) {
    HBCGlobalSymbol* next;
    int string_index;
    size_t i;
    for (i = 0; i < bc->global_count; ++i) {
        uint32_t name_index = bc->globals[i].name_string_index;
        if (name_index < bc->string_count && strcmp(bc->strings[name_index].bytes, name) == 0) return (int)i;
    }
    string_index = add_string(bc, name);
    if (string_index < 0) return -1;
    next = (HBCGlobalSymbol*)realloc(bc->globals, (bc->global_count + 1) * sizeof(HBCGlobalSymbol));
    if (!next) return -1;
    bc->globals = next;
    memset(&bc->globals[bc->global_count], 0, sizeof(HBCGlobalSymbol));
    bc->globals[bc->global_count].name_string_index = (uint32_t)string_index;
    bc->globals[bc->global_count].is_mutable = 0;
    bc->global_count++;
    return (int)(bc->global_count - 1);
}

static int emit_indexed(HbcEmitter* e, HOpcode op, int index) {
    if (index < 0 || index > 0xffff) return 0;
    return emit_op(e, op) && emit_u16(e, (uint16_t)index);
}

static int find_local(FunctionContext* ctx, const char* name) {
    size_t i;
    if (!ctx || !name) return -1;
    for (i = ctx->count; i > 0; --i) { /* innermost declaration wins */
        if (ctx->names[i - 1] && strcmp(ctx->names[i - 1], name) == 0) return (int)(i - 1);
    }
    return -1;
}

static int compile_expression(HbcEmitter* e, FunctionContext* ctx, ASTNode* expr);

static int compile_call(HbcEmitter* e, FunctionContext* ctx, ASTNode* expr) {
    ASTNodeList* arg;
    int global_index;
    int argc = 0;
    global_index = add_global(e->bc, expr->data.call_expr.callee);
    if (!emit_indexed(e, OP_GET_GLOBAL, global_index)) return 0;
    for (arg = expr->data.call_expr.arguments; arg; arg = arg->next) {
        if (!compile_expression(e, ctx, arg->node)) return 0;
        argc++;
    }
    return emit_indexed(e, OP_CALL, argc);
}

static int compile_spawn(HbcEmitter* e, FunctionContext* ctx, ASTNode* call) {
    ASTNodeList* arg;
    int argc = 0;
    int global_index = add_global(e->bc, call->data.call_expr.callee);
    if (!emit_indexed(e, OP_GET_GLOBAL, global_index)) return 0;
    for (arg = call->data.call_expr.arguments; arg; arg = arg->next) {
        if (!compile_expression(e, ctx, arg->node)) return 0;
        argc++;
    }
    return emit_indexed(e, OP_SPAWN, argc);
}

static int add_local(FunctionContext* ctx, const char* name) {
    if (ctx->count >= 256) return -1;
    ctx->names[ctx->count++] = name;
    if (ctx->count > ctx->max_count) ctx->max_count = ctx->count;
    return ctx->count - 1;
}

/* a && b, a || b: short-circuit, result is always a bool. */
static int compile_logical(HbcEmitter* e, FunctionContext* ctx, ASTNode* expr) {
    int is_or = expr->data.binary_op.op == TOKEN_OR;
    size_t shortcut, end;
    if (!compile_expression(e, ctx, expr->data.binary_op.left)) return 0;
    if (is_or && !emit_op(e, OP_NOT)) return 0;
    if (!emit_jump(e, OP_JUMP_IF_FALSE, &shortcut) ||
        !compile_expression(e, ctx, expr->data.binary_op.right) ||
        !emit_op(e, OP_NOT) || !emit_op(e, OP_NOT) ||
        !emit_jump(e, OP_JUMP, &end) || !patch_jump(e, shortcut, e->code_len) ||
        !emit_op(e, is_or ? OP_TRUE : OP_FALSE)) return 0;
    return patch_jump(e, end, e->code_len);
}

static int compile_expression(HbcEmitter* e, FunctionContext* ctx, ASTNode* expr) {
    int index;
    if (!e || !expr) return 0;
    switch (expr->type) {
        case AST_STRING:
            index = add_constant_string(e->bc, expr->data.string_lit.value);
            return emit_indexed(e, OP_CONSTANT, index);
        case AST_NUMBER:
            index = add_constant_int(e->bc, expr->data.number.value);
            return emit_indexed(e, OP_CONSTANT, index);
        case AST_FLOAT:
            index = add_constant_float(e->bc, expr->data.fnumber.value);
            return emit_indexed(e, OP_CONSTANT, index);
        case AST_NIL:
            return emit_op(e, OP_NIL);
        case AST_BOOL:
            return emit_op(e, expr->data.boolean.value ? OP_TRUE : OP_FALSE);
        case AST_IDENTIFIER:
            index = find_local(ctx, expr->data.identifier.name);
            if (index >= 0) return emit_indexed(e, OP_GET_LOCAL, index);
            return emit_op(e, OP_NIL);
        case AST_ARRAY: {
            ASTNodeList* item;
            /* Append one at a time so long literals do not fill the VM stack. */
            if (!emit_op(e, OP_ARRAY)) return 0;
            for (item = expr->data.array.elements; item; item = item->next) {
                if (!compile_expression(e, ctx, item->node) || !emit_op(e, OP_APPEND)) return 0;
            }
            return 1;
        }
        case AST_MAP: {
            ASTNodeList* item;
            if (!emit_op(e, OP_MAP)) return 0;
            for (item = expr->data.map.pairs; item && item->next; item = item->next->next) {
                if (!compile_expression(e, ctx, item->node) || !compile_expression(e, ctx, item->next->node) ||
                    !emit_op(e, OP_MAP_PUT)) return 0;
            }
            return 1;
        }
        case AST_INDEX:
            return compile_expression(e, ctx, expr->data.index.object) &&
                   compile_expression(e, ctx, expr->data.index.index) && emit_op(e, OP_GET_INDEX);
        case AST_CALL_EXPR:
            return compile_call(e, ctx, expr);
        case AST_UNARY_OP:
            if (!compile_expression(e, ctx, expr->data.unary_op.operand)) return 0;
            if (expr->data.unary_op.op == TOKEN_MINUS) return emit_op(e, OP_NEGATE);
            if (expr->data.unary_op.op == TOKEN_BANG) return emit_op(e, OP_NOT);
            return emit_op(e, OP_NIL);
        case AST_BINARY_OP:
            if (expr->data.binary_op.op == TOKEN_AND || expr->data.binary_op.op == TOKEN_OR)
                return compile_logical(e, ctx, expr);
            if (!compile_expression(e, ctx, expr->data.binary_op.left)) return 0;
            if (!compile_expression(e, ctx, expr->data.binary_op.right)) return 0;
            switch (expr->data.binary_op.op) {
                case TOKEN_PLUS: return emit_op(e, OP_ADD);
                case TOKEN_MINUS: return emit_op(e, OP_SUB);
                case TOKEN_STAR: return emit_op(e, OP_MUL);
                case TOKEN_SLASH: return emit_op(e, OP_DIV);
                case TOKEN_PERCENT: return emit_op(e, OP_MOD);
                case TOKEN_EQUAL_EQUAL: return emit_op(e, OP_EQ);
                case TOKEN_BANG_EQUAL: return emit_op(e, OP_NE);
                case TOKEN_LESS: return emit_op(e, OP_LT);
                case TOKEN_LESS_EQUAL: return emit_op(e, OP_LE);
                case TOKEN_GREATER: return emit_op(e, OP_GT);
                case TOKEN_GREATER_EQUAL: return emit_op(e, OP_GE);
                default: return 0;
            }
        default:
            return emit_op(e, OP_NIL);
    }
}

static int compile_statement_body(HbcEmitter* e, FunctionContext* ctx, ASTNode* stmt);

static int compile_statement(HbcEmitter* e, FunctionContext* ctx, ASTNode* stmt) {
    uint32_t outer = e->line;
    int ok;
    if (stmt && stmt->line > 0) e->line = (uint32_t)stmt->line;
    ok = compile_statement_body(e, ctx, stmt);
    e->line = outer;
    return ok;
}

static int compile_block(HbcEmitter* e, FunctionContext* ctx, ASTNode* block) {
    ASTNodeList* cur;
    uint16_t visible;
    if (!block || block->type != AST_BLOCK) return 0;
    visible = ctx->count;
    for (cur = block->data.block.statements; cur; cur = cur->next) {
        if (!compile_statement(e, ctx, cur->node)) return 0;
    }
    ctx->count = visible;
    return 1;
}

static int compile_statement_body(HbcEmitter* e, FunctionContext* ctx, ASTNode* stmt) {
    int print_index;
    if (!stmt) return 1;
    switch (stmt->type) {
        case AST_BLOCK:
            return compile_block(e, ctx, stmt);
        case AST_VARIABLE_DECLARATION: {
            /* The initializer is compiled before the new name becomes visible. */
            int slot;
            if (!compile_expression(e, ctx, stmt->data.variable_declaration.value)) return 0;
            slot = add_local(ctx, stmt->data.variable_declaration.identifier);
            if (slot < 0 || !emit_indexed(e, OP_SET_LOCAL, slot)) return 0;
            return emit_op(e, OP_POP);
        }
        case AST_ASSIGNMENT: {
            int slot = find_local(ctx, stmt->data.assignment.identifier);
            if (slot < 0 || !compile_expression(e, ctx, stmt->data.assignment.value)) return 0;
            if (!emit_indexed(e, OP_SET_LOCAL, slot)) return 0;
            return emit_op(e, OP_POP);
        }
        case AST_SPAWN:
            return compile_spawn(e, ctx, stmt->data.throw_stmt.value);
        case AST_THROW:
            return compile_expression(e, ctx, stmt->data.throw_stmt.value) && emit_op(e, OP_THROW);
        case AST_TRY: {
            /* OP_TRY registers the handler; a caught value arrives on the stack. */
            size_t handler, end;
            uint16_t visible;
            int slot, ok;
            if (!emit_jump(e, OP_TRY, &handler)) return 0;
            ctx->try_depth++;
            ok = compile_block(e, ctx, stmt->data.try_stmt.body);
            ctx->try_depth--;
            if (!ok || !emit_op(e, OP_END_TRY) || !emit_jump(e, OP_JUMP, &end) ||
                !patch_jump(e, handler, e->code_len)) return 0;
            visible = ctx->count;
            slot = add_local(ctx, stmt->data.try_stmt.name);
            if (slot < 0 || !emit_indexed(e, OP_SET_LOCAL, slot) || !emit_op(e, OP_POP) ||
                !compile_block(e, ctx, stmt->data.try_stmt.handler)) return 0;
            ctx->count = visible;
            return patch_jump(e, end, e->code_len);
        }
        case AST_INDEX_ASSIGN:
            return compile_expression(e, ctx, stmt->data.index_assign.object) &&
                   compile_expression(e, ctx, stmt->data.index_assign.index) &&
                   compile_expression(e, ctx, stmt->data.index_assign.value) && emit_op(e, OP_SET_INDEX);
        case AST_PRINT_STATEMENT:
            print_index = add_global(e->bc, "print");
            if (!emit_indexed(e, OP_GET_GLOBAL, print_index)) return 0;
            if (!compile_expression(e, ctx, stmt->data.print_statement.expression)) return 0;
            if (!emit_indexed(e, OP_CALL, 1)) return 0;
            return emit_op(e, OP_POP);
        case AST_EXPR_STATEMENT:
            if (!compile_expression(e, ctx, stmt->data.expr_stmt.expression)) return 0;
            return emit_op(e, OP_POP);
        case AST_IF: {
            size_t else_jump;
            size_t end_jump;
            if (!compile_expression(e, ctx, stmt->data.if_stmt.condition) ||
                !emit_jump(e, OP_JUMP_IF_FALSE, &else_jump) ||
                !compile_block(e, ctx, stmt->data.if_stmt.then_branch)) return 0;
            if (stmt->data.if_stmt.else_branch) {
                if (!emit_jump(e, OP_JUMP, &end_jump) ||
                    !patch_jump(e, else_jump, e->code_len) ||
                    !compile_statement(e, ctx, stmt->data.if_stmt.else_branch) ||
                    !patch_jump(e, end_jump, e->code_len)) return 0;
            } else if (!patch_jump(e, else_jump, e->code_len)) {
                return 0;
            }
            return 1;
        }
        case AST_WHILE:
        case AST_FOR: {
            int is_for = stmt->type == AST_FOR;
            ASTNode* cond = is_for ? stmt->data.for_stmt.condition : stmt->data.while_stmt.condition;
            ASTNode* body = is_for ? stmt->data.for_stmt.body : stmt->data.while_stmt.body;
            LoopContext loop;
            uint16_t visible = ctx->count;
            size_t loop_start, exit_jump = 0, loop_jump, continue_target, i;
            int ok;

            memset(&loop, 0, sizeof(loop));
            loop.parent = ctx->loop;
            loop.try_depth = ctx->try_depth;
            if (is_for && stmt->data.for_stmt.init && !compile_statement(e, ctx, stmt->data.for_stmt.init)) return 0;
            loop_start = e->code_len;
            if (cond && (!compile_expression(e, ctx, cond) || !emit_jump(e, OP_JUMP_IF_FALSE, &exit_jump))) return 0;
            ctx->loop = &loop;
            ok = compile_block(e, ctx, body);
            ctx->loop = loop.parent;
            if (!ok) return 0;
            continue_target = e->code_len;
            if (is_for && stmt->data.for_stmt.update && !compile_statement(e, ctx, stmt->data.for_stmt.update)) return 0;
            if (!emit_jump(e, OP_JUMP, &loop_jump) || !patch_jump(e, loop_jump, loop_start)) return 0;
            if (cond && !patch_jump(e, exit_jump, e->code_len)) return 0;
            for (i = 0; i < loop.break_count; ++i) if (!patch_jump(e, loop.breaks[i], e->code_len)) return 0;
            for (i = 0; i < loop.continue_count; ++i) if (!patch_jump(e, loop.continues[i], continue_target)) return 0;
            ctx->count = visible;
            return 1;
        }
        case AST_BREAK: {
            LoopContext* loop = ctx->loop;
            if (!loop || loop->break_count >= 256) return 0;
            for (int t = ctx->try_depth; t > loop->try_depth; --t) if (!emit_op(e, OP_END_TRY)) return 0;
            return emit_jump(e, OP_JUMP, &loop->breaks[loop->break_count++]);
        }
        case AST_CONTINUE: {
            LoopContext* loop = ctx->loop;
            while (loop && loop->is_switch) loop = loop->parent;
            if (!loop || loop->continue_count >= 256) return 0;
            for (int t = ctx->try_depth; t > loop->try_depth; --t) if (!emit_op(e, OP_END_TRY)) return 0;
            return emit_jump(e, OP_JUMP, &loop->continues[loop->continue_count++]);
        }
        case AST_RETURN:
            if (stmt->data.return_stmt.value) {
                if (!compile_expression(e, ctx, stmt->data.return_stmt.value)) return 0;
            } else if (!emit_op(e, OP_NIL)) {
                return 0;
            }
            return emit_op(e, OP_RETURN);
        case AST_SWITCH: {
            ASTNodeList* item;
            size_t* end_jumps = NULL;
            size_t end_count = 0;
            size_t end_cap = 0;
            ASTNode* default_body = NULL;
            LoopContext loop;
            uint16_t visible = ctx->count;
            int switch_slot = add_local(ctx, "<switch>");
            if (switch_slot < 0) return 0;
            memset(&loop, 0, sizeof(loop));
            loop.parent = ctx->loop;
            loop.try_depth = ctx->try_depth;
            loop.is_switch = 1;
            if (!compile_expression(e, ctx, stmt->data.switch_stmt.expression) ||
                !emit_indexed(e, OP_SET_LOCAL, switch_slot) || !emit_op(e, OP_POP)) return 0;
            ctx->loop = &loop; /* break leaves the switch */
            for (item = stmt->data.switch_stmt.cases; item; item = item->next) {
                ASTNode* case_node = item->node;
                size_t next_case;
                if (!case_node->data.case_stmt.value) { default_body = case_node->data.case_stmt.body; continue; }
                if (!emit_indexed(e, OP_GET_LOCAL, switch_slot) ||
                    !compile_expression(e, ctx, case_node->data.case_stmt.value) ||
                    !emit_op(e, OP_EQ) || !emit_jump(e, OP_JUMP_IF_FALSE, &next_case) ||
                    !compile_block(e, ctx, case_node->data.case_stmt.body)) { free(end_jumps); return 0; }
                if (end_count == end_cap) {
                    size_t next_cap = end_cap ? end_cap * 2 : 4;
                    size_t* next = (size_t*)realloc(end_jumps, next_cap * sizeof(size_t));
                    if (!next) { free(end_jumps); return 0; }
                    end_jumps = next; end_cap = next_cap;
                }
                if (!emit_jump(e, OP_JUMP, &end_jumps[end_count++]) || !patch_jump(e, next_case, e->code_len)) { free(end_jumps); return 0; }
            }
            if (default_body && !compile_block(e, ctx, default_body)) { free(end_jumps); return 0; }
            for (size_t i = 0; i < end_count; ++i) if (!patch_jump(e, end_jumps[i], e->code_len)) { free(end_jumps); return 0; }
            for (size_t i = 0; i < loop.break_count; ++i) if (!patch_jump(e, loop.breaks[i], e->code_len)) { free(end_jumps); return 0; }
            ctx->loop = loop.parent;
            ctx->count = visible;
            free(end_jumps);
            return 1;
        }
        case AST_PACKAGE:
        case AST_IMPORT:
            return 1;
        default:
            return 1;
    }
}

static int collect_functions(ASTNode* ast, ASTNode*** out_functions, size_t* out_count) {
    ASTNodeList* cur;
    ASTNode** items = NULL;
    size_t count = 0;

    if (!ast || ast->type != AST_PROGRAM) return 0;
    for (cur = ast->data.program.declarations; cur; cur = cur->next) {
        if (cur->node && cur->node->type == AST_FUNCTION) {
            ASTNode** next = (ASTNode**)realloc(items, (count + 1) * sizeof(ASTNode*));
            if (!next) {
                free(items);
                return 0;
            }
            items = next;
            items[count++] = cur->node;
        }
    }
    *out_functions = items;
    *out_count = count;
    return 1;
}

static int function_index_by_name(ASTNode** functions, size_t count, const char* name) {
    size_t i;
    if (!name) return -1;
    for (i = 0; i < count; ++i) {
        if (functions[i]->data.function.name && strcmp(functions[i]->data.function.name, name) == 0) return (int)i;
    }
    return -1;
}

static HBytecode* hosc_build_ast_bytecode(ASTNode* ast) {
    HbcEmitter e;
    HBytecode* bc;
    size_t i;
    ASTNode** functions = NULL;
    size_t function_count = 0;
    int main_index;

    if (!collect_functions(ast, &functions, &function_count) || function_count == 0) return NULL;
    main_index = function_index_by_name(functions, function_count, "main");
    if (main_index < 0) {
        free(functions);
        return NULL;
    }

    bc = (HBytecode*)malloc(sizeof(HBytecode));
    if (!bc) {
        free(functions);
        return NULL;
    }
    hbytecode_init(bc);
    bc->function_count = function_count;
    bc->functions = (HBCFunction*)calloc(function_count, sizeof(HBCFunction));
    if (!bc->functions) {
        free(functions);
        free(bc);
        return NULL;
    }
    bc->entry_function_index = (uint32_t)main_index;

    memset(&e, 0, sizeof(e));
    e.bc = bc;
    e.functions = functions;
    e.function_count = function_count;

    for (i = 0; i < function_count; ++i) {
        ASTNode* fn = functions[i];
        int name_index = add_string(bc, fn->data.function.name ? fn->data.function.name : "");
        if (name_index < 0) goto fail;
        bc->functions[i].name_string_index = (uint32_t)name_index;
        bc->functions[i].arity = (uint16_t)fn->data.function.param_count;
        bc->functions[i].local_count = (uint16_t)(fn->data.function.param_count + 1);
        bc->functions[i].max_stack = 64;
        bc->functions[i].flags = 0;
    }

    for (i = 0; i < function_count; ++i) {
        ASTNode* fn = functions[i];
        FunctionContext ctx;
        size_t start = e.code_len;
        size_t param;
        memset(&ctx, 0, sizeof(ctx));
        ctx.function = fn;
        ctx.count = 1; /* Slot zero holds the callee. */
        ctx.max_count = 1;
        for (param = 0; param < fn->data.function.param_count; ++param) {
            if (add_local(&ctx, fn->data.function.params[param]) < 0) goto fail;
        }
        bc->functions[i].code_offset = (uint32_t)start;
        e.function_start = start;
        if (!compile_block(&e, &ctx, fn->data.function.body)) goto fail;
        /* Always emit: jumps may target the end of the function. */
        if (!emit_op(&e, OP_NIL) || !emit_op(&e, OP_RETURN)) goto fail;
        bc->functions[i].local_count = ctx.max_count;
        bc->functions[i].code_size = (uint32_t)(e.code_len - start);
    }

    bc->code = e.code;
    bc->lines = e.lines;
    bc->code_size = e.code_len;
    free(functions);
    return bc;

fail:
    free(functions);
    free(e.code);
    free(e.lines);
    hbytecode_free(bc);
    free(bc);
    return NULL;
}

static int hosc_looks_like_framework_script(const char* source) {
    const char* markers[] = {
        "window(",
        "text(",
        "loop(",
        "pump_events(",
        "on_click(",
        "on_key(",
        "on_mouse_move(",
        "win32_message_box(",
    };
    size_t i;
    if (!source) return 0;
    for (i = 0; i < sizeof(markers) / sizeof(markers[0]); ++i) {
        const char* hit = source;
        while ((hit = strstr(hit, markers[i])) != NULL) {
            /* Ignore matches inside a longer name such as draw_text( or obj.loop( */
            char before = hit == source ? ' ' : hit[-1];
            if (!isalnum((unsigned char)before) && before != '_' && before != '.') return 1;
            ++hit;
        }
    }
    return 0;
}

HoscCompileResult hosc_compile_memory(
    const char* display_path,
    const char* source,
    size_t length,
    const HoscCompileOptions* options) {
    HoscCompileResult result;
    HDiagnosticBag* diagnostics;
    ASTNode* ast;
    char* source_copy = NULL;
    (void)options;

    result.success = false;
    result.bytecode = NULL;
    diagnostics = (HDiagnosticBag*)malloc(sizeof(HDiagnosticBag));
    if (!diagnostics) {
        result.diagnostics = NULL;
        return result;
    }
    hosc_diag_bag_init(diagnostics);
    result.diagnostics = diagnostics;

    if (!source) {
        hosc_diag_bag_add(
            diagnostics,
            HOSC_DIAG_ERROR,
            "H001",
            display_path,
            (HoscSourceSpan){1, 1, 1, 1},
            "source buffer is null");
        return result;
    }

    if (length == 0) length = strlen(source);
    source_copy = (char*)malloc(length + 1);
    if (!source_copy) {
        hosc_diag_bag_add(diagnostics, HOSC_DIAG_ERROR, "H900", display_path,
            (HoscSourceSpan){1, 1, 1, 1}, "failed to allocate source buffer");
        return result;
    }
    memcpy(source_copy, source, length);
    source_copy[length] = '\0';
    source = source_copy;

    if (hosc_looks_like_framework_script(source)) {
        hosc_diag_bag_add(
            diagnostics,
            HOSC_DIAG_ERROR,
            "H003",
            display_path,
            (HoscSourceSpan){1, 1, 1, 1},
            "detected framework GUI script. Run it with the platform-native framework/bin/hosc_framework executable");
        free(source_copy);
        return result;
    }

    ast = parser_parse(source);
    if (!ast) {
        const char* parse_error = parser_get_last_error();
        int err_line = 1, err_col = 1, err_end_line = 1, err_end_col = 1;
        const char* code = "H002";
        parser_get_last_error_span(&err_line, &err_col, &err_end_line, &err_end_col);
        if (parse_error) {
            if (strstr(parse_error, "unterminated") || strstr(parse_error, "literal overflow") ||
                strstr(parse_error, "invalid float") || strstr(parse_error, "tokenization failed")) {
                code = "H101";
            } else if (strstr(parse_error, "unknown function")) {
                code = "H205";
            } else if (strstr(parse_error, "unknown keyword") || strstr(parse_error, "unexpected")) {
                code = "H104";
            }
        }

        hosc_diag_bag_add(
            diagnostics,
            HOSC_DIAG_ERROR,
            code,
            display_path,
            (HoscSourceSpan){err_line, err_col, err_end_line, err_end_col},
            parse_error ? parse_error : "parse failed");
        free(source_copy);
        return result;
    }

    {
        ASTNodeList* declaration;
        int has_main = 0;
        for (declaration = ast->data.program.declarations; declaration; declaration = declaration->next) {
            ASTNode* node = declaration->node;
            if (node && node->type == AST_FUNCTION && node->data.function.name &&
                strcmp(node->data.function.name, "main") == 0) {
                has_main = 1;
                break;
            }
        }
        if (!has_main) {
            hosc_diag_bag_add(diagnostics, HOSC_DIAG_ERROR, "H001", display_path,
                (HoscSourceSpan){1, 1, 1, 1}, "compiler expected a 'func main()' entry point");
            ast_release_arena();
            free(source_copy);
            return result;
        }
    }

    if (!hosc_type_check(ast, diagnostics, display_path)) {
        ast_release_arena();
        free(source_copy);
        return result;
    }

    result.bytecode = hosc_build_ast_bytecode(ast);
    ast_release_arena();
    free(source_copy);
    if (!result.bytecode) {
        hosc_diag_bag_add(
            diagnostics,
            HOSC_DIAG_ERROR,
            "H900",
            display_path,
            (HoscSourceSpan){1, 1, 1, 1},
            "failed to emit bytecode");
        return result;
    }

    result.success = true;
    return result;
}

/*
 * Only functions run, so statements outside them are silently dead code.
 * Scans the unmerged entry file, which keeps line numbers correct with imports.
 */
static void warn_dead_top_level(const char* path, HDiagnosticBag* diagnostics) {
    size_t length = 0;
    char* source = hosc_read_file(path, &length);
    const char* text = source;
    Token* tokens;
    int i, depth = 0, last_line = 0;

    if (!source) return;
    if (strncmp(text, "\xEF\xBB\xBF", 3) == 0) text += 3; /* UTF-8 BOM */
    tokens = lexer_tokenize(text);
    for (i = 0; tokens && tokens[i].type != TOKEN_EOF; ++i) {
        TokenType type = tokens[i].type;
        if (type == TOKEN_LBRACE) {
            depth++;
        } else if (type == TOKEN_RBRACE) {
            depth--;
        } else if (depth != 0 || type == TOKEN_SEMICOLON) {
            continue;
        } else if (type == TOKEN_PACKAGE || type == TOKEN_IMPORT || type == TOKEN_FUNC) {
            /* Skip the whole declaration line, or the function header up to '{'. */
            int line = tokens[i].line;
            while (tokens[i + 1].type != TOKEN_EOF && tokens[i + 1].type != TOKEN_LBRACE &&
                   (type == TOKEN_FUNC || (tokens[i + 1].line == line && tokens[i + 1].type != TOKEN_SEMICOLON))) {
                ++i;
            }
        } else if (tokens[i].line != last_line) {
            last_line = tokens[i].line;
            hosc_diag_bag_add(diagnostics, HOSC_DIAG_WARNING, "H208", path,
                (HoscSourceSpan){last_line, tokens[i].column, last_line, tokens[i].column + 1},
                "code outside a func is never run");
        }
    }
    free_tokens(tokens);
    free(source);
}

HoscCompileResult hosc_compile_file(const char* path, const HoscCompileOptions* options) {
    HoscCompileResult result;
    char* source;

    source = resolve_imports_for_file(path);
    if (!source) {
        HDiagnosticBag* diagnostics;
        const char* err = g_last_resolution_error[0] ? g_last_resolution_error : "failed to read source file or resolve imports";
        const char* err_file = g_last_resolution_file[0] ? g_last_resolution_file : path;
        int err_line = g_last_resolution_line > 0 ? g_last_resolution_line : 1;

        result.success = false;
        result.bytecode = NULL;
        diagnostics = (HDiagnosticBag*)malloc(sizeof(HDiagnosticBag));
        result.diagnostics = diagnostics;
        if (diagnostics) {
            hosc_diag_bag_init(diagnostics);
            hosc_diag_bag_add(
                diagnostics,
                HOSC_DIAG_ERROR,
                "H000",
                err_file,
                (HoscSourceSpan){err_line, 1, err_line, 1},
                err);
        }
        return result;
    }


    result = hosc_compile_memory(path, source, strlen(source), options);
    free(source);
    origins_apply(&result);
    if (result.success) warn_dead_top_level(path, result.diagnostics);
    return result;
}

static int write_u8(FILE* file, uint8_t value) {
    return fwrite(&value, 1, 1, file) == 1;
}

static int write_u16_le(FILE* file, uint16_t value) {
    unsigned char b[2] = {(unsigned char)value, (unsigned char)(value >> 8)};
    return fwrite(b, 1, sizeof(b), file) == sizeof(b);
}

static int write_u32_le(FILE* file, uint32_t value) {
    unsigned char b[4] = {(unsigned char)value, (unsigned char)(value >> 8),
        (unsigned char)(value >> 16), (unsigned char)(value >> 24)};
    return fwrite(b, 1, sizeof(b), file) == sizeof(b);
}

static int write_u64_le(FILE* file, uint64_t value) {
    unsigned char b[8];
    size_t i;
    for (i = 0; i < sizeof(b); ++i) b[i] = (unsigned char)(value >> (i * 8));
    return fwrite(b, 1, sizeof(b), file) == sizeof(b);
}

bool hosc_write_bytecode_file(const char* path, const HBytecode* bytecode) {
    FILE* file;
    size_t i;
    int ok = 1;

    if (!path || !bytecode) return false;

    file = fopen(path, "wb");
    if (!file) return false;

    ok = fwrite(HBC_MAGIC, 1, 4, file) == 4 &&
        write_u16_le(file, bytecode->version_major) && write_u16_le(file, bytecode->version_minor) &&
        write_u32_le(file, 0) && write_u32_le(file, (uint32_t)bytecode->string_count) &&
        write_u32_le(file, (uint32_t)bytecode->constant_count) && write_u32_le(file, (uint32_t)bytecode->global_count) &&
        write_u32_le(file, (uint32_t)bytecode->function_count) && write_u32_le(file, (uint32_t)bytecode->code_size) &&
        write_u32_le(file, bytecode->entry_function_index);
    for (i = 0; i < bytecode->string_count; ++i) {
        uint32_t count32 = bytecode->strings[i].length;
        ok = ok && write_u32_le(file, count32) &&
            (!count32 || fwrite(bytecode->strings[i].bytes, 1, count32, file) == count32);
    }
    for (i = 0; i < bytecode->constant_count; ++i) {
        const HBCConstant* c = &bytecode->constants[i];
        uint64_t bits;
        ok = ok && write_u8(file, c->tag);
        if (c->tag == HBC_CONST_INT) {
            memcpy(&bits, &c->as.int_value, sizeof(bits));
            ok = ok && write_u64_le(file, bits);
        } else if (c->tag == HBC_CONST_FLOAT) {
            memcpy(&bits, &c->as.float_value, sizeof(bits));
            ok = ok && write_u64_le(file, bits);
        } else if (c->tag == HBC_CONST_STRING) {
            ok = ok && write_u32_le(file, c->as.string_index);
        } else ok = 0;
    }
    for (i = 0; i < bytecode->global_count; ++i) {
        const HBCGlobalSymbol* g = &bytecode->globals[i];
        ok = ok && write_u32_le(file, g->name_string_index) && write_u8(file, g->is_mutable);
    }
    for (i = 0; i < bytecode->function_count; ++i) {
        const HBCFunction* f = &bytecode->functions[i];
        ok = ok && write_u32_le(file, f->name_string_index) && write_u16_le(file, f->arity) &&
            write_u16_le(file, f->local_count) && write_u16_le(file, f->max_stack) && write_u16_le(file, f->flags) &&
            write_u32_le(file, f->code_offset) && write_u32_le(file, f->code_size);
    }
    ok = ok && (!bytecode->code_size || fwrite(bytecode->code, 1, bytecode->code_size, file) == bytecode->code_size);
    if (fclose(file) != 0) ok = 0;
    return ok != 0;
}

void hosc_compile_result_free(HoscCompileResult* result) {
    if (!result) return;
    if (result->bytecode) {
        hbytecode_free(result->bytecode);
        free(result->bytecode);
    }
    if (result->diagnostics) {
        hosc_diag_bag_free(result->diagnostics);
        free(result->diagnostics);
    }
    result->bytecode = NULL;
    result->diagnostics = NULL;
    result->success = false;
}
