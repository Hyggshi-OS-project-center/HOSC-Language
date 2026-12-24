/* Standard library: strings, math, input and files. */
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "hosc_builtins.h"
#include "hvm_api.h"

#define MAX_TEXT (16u * 1024u * 1024u) /* largest string a builtin will build */

#define NATIVE(name) static bool name(HVM* vm, int argc, const HValue* argv, HValue* out)

static bool fail(HVM* vm, const char* message) {
    hvm_set_error(vm, message);
    return false;
}

static const HStringObject* text(HValue v) {
    if (v.tag != HVAL_OBJ || !v.as.object || v.as.object->kind != HOBJ_STRING) return NULL;
    return (const HStringObject*)v.as.object;
}

static bool give_text(HVM* vm, const char* chars, size_t length, HValue* out) {
    HStringObject* s = length <= MAX_TEXT ? hvm_string_new(vm, chars, (uint32_t)length) : NULL;
    if (!s) return fail(vm, "string is too large");
    *out = hvm_value_object((HObject*)s);
    return true;
}

static bool number(HValue v, double* out) {
    if (v.tag == HVAL_INT) *out = (double)v.as.integer;
    else if (v.tag == HVAL_FLOAT) *out = v.as.floating;
    else return false;
    return true;
}

/* Converting a double outside this range to int64 is undefined behaviour. */
static bool give_int(HVM* vm, double d, HValue* out) {
    if (!(d >= -9.2e18 && d <= 9.2e18)) return fail(vm, "number does not fit in an int");
    *out = hvm_value_int((int64_t)d);
    return true;
}

/* UTF-8: byte offset of code point `n`, and code points before byte `end`. */
static size_t byte_of(const HStringObject* s, int64_t n) {
    size_t i = 0;
    while (i < s->length && n > 0) {
        ++i;
        while (i < s->length && (s->chars[i] & 0xC0) == 0x80) ++i;
        --n;
    }
    return i;
}

static int64_t points_before(const HStringObject* s, size_t end) {
    size_t i;
    int64_t count = 0;
    for (i = 0; i < end; ++i) if ((s->chars[i] & 0xC0) != 0x80) ++count;
    return count;
}

static HArrayObject* object_of(HValue v, HObjectKind kind) {
    if (v.tag != HVAL_OBJ || !v.as.object || v.as.object->kind != kind) return NULL;
    return (HArrayObject*)v.as.object;
}

NATIVE(lib_len) {
    HArrayObject* a = object_of(argv[0], HOBJ_ARRAY);
    HArrayObject* m = object_of(argv[0], HOBJ_MAP);
    const HStringObject* s = text(argv[0]);
    (void)argc;
    if (a) *out = hvm_value_int((int64_t)a->count);
    else if (m) *out = hvm_value_int((int64_t)(m->count / 2));
    else if (s) *out = hvm_value_int(points_before(s, s->length)); /* UTF-8 code points */
    else return fail(vm, "len requires an array, a map or a string");
    return true;
}

NATIVE(lib_push) {
    HArrayObject* array = object_of(argv[0], HOBJ_ARRAY);
    (void)argc;
    if (!array || !hvm_array_push(vm, array, &argv[1])) return fail(vm, "push requires an array");
    *out = hvm_value_nil();
    return true;
}

NATIVE(lib_pop) {
    HArrayObject* array = object_of(argv[0], HOBJ_ARRAY);
    (void)argc;
    if (!array || array->count == 0) return fail(vm, "pop requires a non-empty array");
    *out = array->items[--array->count];
    return true;
}

NATIVE(lib_has) {
    HArrayObject* map = object_of(argv[0], HOBJ_MAP);
    (void)argc;
    if (!map || !text(argv[1])) return fail(vm, "has(map, key): expected a map and a string");
    *out = hvm_value_bool(hvm_map_get(map, (const HStringObject*)argv[1].as.object) != NULL);
    return true;
}

/* The keys in the order they were first added. */
NATIVE(lib_keys) {
    HArrayObject* map = object_of(argv[0], HOBJ_MAP);
    HArrayObject* array;
    size_t i;
    (void)argc;
    if (!map) return fail(vm, "keys requires a map");
    array = hvm_array_new(vm); /* nothing else allocates before it is returned */
    if (!array) return fail(vm, "out of memory");
    for (i = 0; i < map->count; i += 2) {
        if (!hvm_array_push(vm, array, &map->items[i])) return fail(vm, "out of memory");
    }
    *out = hvm_value_object((HObject*)array);
    return true;
}

NATIVE(lib_remove) {
    HArrayObject* map = object_of(argv[0], HOBJ_MAP);
    (void)argc;
    if (!map || !text(argv[1])) return fail(vm, "remove(map, key): expected a map and a string");
    *out = hvm_value_bool(hvm_map_remove(map, (const HStringObject*)argv[1].as.object));
    return true;
}

NATIVE(lib_str) {
    char buffer[64];
    const char* t = buffer;
    (void)argc;
    if (text(argv[0])) { *out = argv[0]; return true; }
    if (argv[0].tag == HVAL_INT) snprintf(buffer, sizeof(buffer), "%lld", (long long)argv[0].as.integer);
    else if (argv[0].tag == HVAL_FLOAT) snprintf(buffer, sizeof(buffer), "%g", argv[0].as.floating);
    else if (argv[0].tag == HVAL_BOOL) t = argv[0].as.boolean ? "true" : "false";
    else if (argv[0].tag == HVAL_NIL) t = "nil";
    else return fail(vm, "str: arrays are not supported");
    return give_text(vm, t, strlen(t), out);
}

static bool parse_number(const HStringObject* s, double* result) {
    char* end;
    *result = strtod(s->chars, &end);
    while (*end == ' ' || *end == '\r' || *end == '\n' || *end == '\t') ++end;
    return end != s->chars && *end == '\0';
}

NATIVE(lib_int) {
    double d;
    const HStringObject* s = text(argv[0]);
    (void)argc;
    if (argv[0].tag == HVAL_INT) { *out = argv[0]; return true; }
    if (s) {
        /* Parse whole numbers exactly; a double cannot hold every int64. */
        char* end;
        long long whole;
        errno = 0;
        whole = strtoll(s->chars, &end, 10);
        while (*end == ' ' || *end == '\r' || *end == '\n' || *end == '\t') ++end;
        if (end != s->chars && *end == '\0' && errno == 0) { *out = hvm_value_int(whole); return true; }
        if (!parse_number(s, &d)) return fail(vm, "int: the text is not a number");
    } else if (!number(argv[0], &d)) {
        return fail(vm, "int: expected a number or a string");
    }
    return give_int(vm, trunc(d), out);
}

NATIVE(lib_float) {
    double d;
    const HStringObject* s = text(argv[0]);
    (void)argc;
    if (s ? !parse_number(s, &d) : !number(argv[0], &d)) return fail(vm, "float: the value is not a number");
    *out = hvm_value_float(d);
    return true;
}

NATIVE(lib_substr) {
    const HStringObject* s = text(argv[0]);
    size_t from, to;
    (void)argc;
    if (!s || argv[1].tag != HVAL_INT || argv[2].tag != HVAL_INT || argv[1].as.integer < 0 || argv[2].as.integer < 0)
        return fail(vm, "substr(text, start, count): start and count must be ints >= 0");
    from = byte_of(s, argv[1].as.integer);
    for (to = from; to < s->length && points_before(s, to) - points_before(s, from) < argv[2].as.integer; ) {
        ++to;
        while (to < s->length && (s->chars[to] & 0xC0) == 0x80) ++to;
    }
    return give_text(vm, s->chars + from, to - from, out);
}

NATIVE(lib_find) {
    const HStringObject* s = text(argv[0]);
    const HStringObject* sub = text(argv[1]);
    const char* hit;
    (void)argc;
    if (!s || !sub) return fail(vm, "find: expected two strings");
    hit = strstr(s->chars, sub->chars);
    *out = hvm_value_int(hit ? points_before(s, (size_t)(hit - s->chars)) : -1);
    return true;
}

/* Keeps the new array on the stack so the collector can see it while filling. */
NATIVE(lib_split) {
    const HStringObject* s = text(argv[0]);
    const HStringObject* sep = text(argv[1]);
    const char* from;
    HArrayObject* array;
    (void)argc;
    if (!s || !sep || sep->length == 0) return fail(vm, "split: expected a string and a non-empty separator");
    if (vm->stack_top >= vm->stack + HVM_STACK_MAX) return fail(vm, "stack overflow");
    array = hvm_array_new(vm);
    if (!array) return fail(vm, "out of memory");
    *vm->stack_top++ = hvm_value_object((HObject*)array);
    from = s->chars;
    for (;;) {
        const char* hit = strstr(from, sep->chars);
        HValue part;
        if (!give_text(vm, from, hit ? (size_t)(hit - from) : strlen(from), &part) || !hvm_array_push(vm, array, &part)) {
            --vm->stack_top;
            return fail(vm, "split: out of memory");
        }
        if (!hit) break;
        from = hit + sep->length;
    }
    *out = *--vm->stack_top;
    return true;
}

typedef struct { char* data; size_t length, capacity; } Buffer;

static bool append(Buffer* b, const char* chars, size_t n) {
    if (n > MAX_TEXT - b->length) return false;
    if (b->length + n + 1 > b->capacity) {
        size_t capacity = (b->length + n + 1) * 2;
        char* data = (char*)realloc(b->data, capacity);
        if (!data) return false;
        b->data = data;
        b->capacity = capacity;
    }
    memcpy(b->data + b->length, chars, n);
    b->length += n;
    return true;
}

static bool finish(HVM* vm, Buffer* b, bool ok, HValue* out) {
    ok = ok ? give_text(vm, b->data ? b->data : "", b->length, out) : fail(vm, "string is too large");
    free(b->data);
    return ok;
}

NATIVE(lib_join) {
    const HStringObject* sep = text(argv[1]);
    const HArrayObject* a;
    Buffer b = {0};
    size_t i;
    bool ok = true;
    (void)argc;
    if (argv[0].tag != HVAL_OBJ || !argv[0].as.object || argv[0].as.object->kind != HOBJ_ARRAY || !sep)
        return fail(vm, "join: expected an array and a string");
    a = (const HArrayObject*)argv[0].as.object;
    for (i = 0; ok && i < a->count; ++i) {
        char number_text[64];
        const HStringObject* item = text(a->items[i]);
        if (i) ok = append(&b, sep->chars, sep->length);
        if (item) {
            ok = ok && append(&b, item->chars, item->length);
        } else if (a->items[i].tag == HVAL_INT) {
            snprintf(number_text, sizeof(number_text), "%lld", (long long)a->items[i].as.integer);
            ok = ok && append(&b, number_text, strlen(number_text));
        } else if (a->items[i].tag == HVAL_FLOAT) {
            snprintf(number_text, sizeof(number_text), "%g", a->items[i].as.floating);
            ok = ok && append(&b, number_text, strlen(number_text));
        } else {
            free(b.data);
            return fail(vm, "join: items must be strings or numbers");
        }
    }
    return finish(vm, &b, ok, out);
}

NATIVE(lib_replace) {
    const HStringObject* s = text(argv[0]);
    const HStringObject* old = text(argv[1]);
    const HStringObject* fresh = text(argv[2]);
    const char* from;
    const char* hit;
    Buffer b = {0};
    bool ok = true;
    (void)argc;
    if (!s || !old || !fresh || old->length == 0) return fail(vm, "replace: expected three strings, the second not empty");
    from = s->chars;
    while (ok && (hit = strstr(from, old->chars)) != NULL) {
        ok = append(&b, from, (size_t)(hit - from)) && append(&b, fresh->chars, fresh->length);
        from = hit + old->length;
    }
    ok = ok && append(&b, from, strlen(from));
    return finish(vm, &b, ok, out);
}

/* upper/lower change ASCII letters only. */
static bool change_case(HVM* vm, HValue v, char low, char high, int shift, HValue* out) {
    const HStringObject* s = text(v);
    char* copy;
    size_t i;
    bool ok;
    if (!s) return fail(vm, "upper/lower: expected a string");
    copy = (char*)malloc((size_t)s->length + 1);
    if (!copy) return fail(vm, "out of memory");
    for (i = 0; i < s->length; ++i) {
        char c = s->chars[i];
        copy[i] = (c >= low && c <= high) ? (char)(c + shift) : c;
    }
    ok = give_text(vm, copy, s->length, out);
    free(copy);
    return ok;
}
NATIVE(lib_upper) { (void)argc; return change_case(vm, argv[0], 'a', 'z', 'A' - 'a', out); }
NATIVE(lib_lower) { (void)argc; return change_case(vm, argv[0], 'A', 'Z', 'a' - 'A', out); }

NATIVE(lib_trim) {
    const HStringObject* s = text(argv[0]);
    size_t from = 0, to;
    (void)argc;
    if (!s) return fail(vm, "trim: expected a string");
    to = s->length;
    while (from < to && strchr(" \t\r\n", s->chars[from])) ++from;
    while (to > from && strchr(" \t\r\n", s->chars[to - 1])) --to;
    return give_text(vm, s->chars + from, to - from, out);
}

NATIVE(lib_abs) {
    (void)argc;
    if (argv[0].tag == HVAL_INT) {
        int64_t v = argv[0].as.integer;
        if (v == INT64_MIN) return fail(vm, "abs: result does not fit in an int");
        *out = hvm_value_int(v < 0 ? -v : v);
    } else if (argv[0].tag == HVAL_FLOAT) {
        *out = hvm_value_float(fabs(argv[0].as.floating));
    } else {
        return fail(vm, "abs: expected a number");
    }
    return true;
}

static bool pick(HVM* vm, const HValue* argv, bool want_max, HValue* out) {
    double a, b;
    bool first;
    if (!number(argv[0], &a) || !number(argv[1], &b)) return fail(vm, "min/max: expected numbers");
    if (argv[0].tag == HVAL_INT && argv[1].tag == HVAL_INT)
        first = want_max ? argv[0].as.integer >= argv[1].as.integer : argv[0].as.integer <= argv[1].as.integer;
    else
        first = want_max ? a >= b : a <= b;
    *out = argv[first ? 0 : 1];
    return true;
}
NATIVE(lib_min) { (void)argc; return pick(vm, argv, false, out); }
NATIVE(lib_max) { (void)argc; return pick(vm, argv, true, out); }

static bool rounded(HVM* vm, HValue v, double (*fn)(double), HValue* out) {
    double d;
    if (v.tag == HVAL_INT) { *out = v; return true; }
    if (!number(v, &d)) return fail(vm, "floor/ceil/round: expected a number");
    return give_int(vm, fn(d), out);
}
NATIVE(lib_floor) { (void)argc; return rounded(vm, argv[0], floor, out); }
NATIVE(lib_ceil) { (void)argc; return rounded(vm, argv[0], ceil, out); }
NATIVE(lib_round) { (void)argc; return rounded(vm, argv[0], round, out); }

NATIVE(lib_sqrt) {
    double d;
    (void)argc;
    if (!number(argv[0], &d) || d < 0) return fail(vm, "sqrt: expected a number >= 0");
    *out = hvm_value_float(sqrt(d));
    return true;
}

NATIVE(lib_pow) {
    double a, b;
    (void)argc;
    if (!number(argv[0], &a) || !number(argv[1], &b)) return fail(vm, "pow: expected numbers");
    *out = hvm_value_float(pow(a, b));
    return true;
}

/* xorshift64: fine for games, not for secrets. */
static uint64_t next_random(void) {
    static uint64_t state;
    if (!state) state = (uint64_t)time(NULL) * 2654435761u + (uint64_t)clock() + 1u;
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return state;
}

NATIVE(lib_random) {
    (void)vm; (void)argc; (void)argv;
    *out = hvm_value_float((double)(next_random() >> 11) / 9007199254740992.0);
    return true;
}

NATIVE(lib_random_int) {
    uint64_t span, value;
    (void)argc;
    if (argv[0].tag != HVAL_INT || argv[1].tag != HVAL_INT || argv[0].as.integer > argv[1].as.integer)
        return fail(vm, "random_int(low, high): expected ints with low <= high");
    span = (uint64_t)argv[1].as.integer - (uint64_t)argv[0].as.integer + 1u; /* 0 means the full range */
    value = next_random();
    if (span) value %= span;
    *out = hvm_value_int((int64_t)((uint64_t)argv[0].as.integer + value));
    return true;
}

NATIVE(lib_input) {
    const HStringObject* prompt = text(argv[0]);
    Buffer b = {0};
    int c;
    bool ok = true;
    (void)argc;
    if (!prompt) return fail(vm, "input: the prompt must be a string");
    fputs(prompt->chars, stdout);
    fflush(stdout);
    while (ok && (c = getchar()) != EOF && c != '\n') {
        char byte = (char)c;
        ok = append(&b, &byte, 1);
    }
    if (ok && b.length == 0 && feof(stdin)) { free(b.data); return fail(vm, "input: end of input"); }
    if (b.length && b.data[b.length - 1] == '\r') --b.length;
    return finish(vm, &b, ok, out);
}

NATIVE(lib_read_file) {
    const HStringObject* path = text(argv[0]);
    FILE* file;
    Buffer b = {0};
    char chunk[4096];
    size_t n;
    bool ok = true;
    (void)argc;
    if (!path) return fail(vm, "read_file: the path must be a string");
    file = fopen(path->chars, "rb");
    if (!file) return fail(vm, "read_file: cannot open the file");
    while (ok && (n = fread(chunk, 1, sizeof(chunk), file)) > 0) ok = append(&b, chunk, n);
    if (ferror(file)) { fclose(file); free(b.data); return fail(vm, "read_file: read failed"); }
    fclose(file);
    return finish(vm, &b, ok, out);
}

NATIVE(lib_write_file) {
    const HStringObject* path = text(argv[0]);
    const HStringObject* content = text(argv[1]);
    FILE* file;
    bool ok;
    (void)argc;
    if (!path || !content) return fail(vm, "write_file: expected a path and a string");
    file = fopen(path->chars, "wb");
    if (!file) return fail(vm, "write_file: cannot open the file");
    ok = fwrite(content->chars, 1, content->length, file) == content->length;
    if (fclose(file) != 0 || !ok) return fail(vm, "write_file: write failed");
    *out = hvm_value_nil();
    return true;
}

NATIVE(lib_file_exists) {
    const HStringObject* path = text(argv[0]);
    FILE* file;
    (void)argc;
    if (!path) return fail(vm, "file_exists: the path must be a string");
    file = fopen(path->chars, "rb");
    if (file) fclose(file);
    *out = hvm_value_bool(file != NULL);
    return true;
}

NATIVE(lib_bytes_of_string) {
    const HStringObject* string = text(argv[0]);
    HArrayObject* array;
    HValue root;
    HValue* root_slot;
    size_t i;
    (void)argc;
    if (!string) return fail(vm, "bytes_of_string: expected a string");
    if (vm->stack_top >= vm->stack + HVM_STACK_MAX) return fail(vm, "bytes_of_string: VM stack is full");
    array = hvm_array_new(vm);
    if (!array) return fail(vm, "bytes_of_string: out of memory");
    root = hvm_value_object((HObject*)array);
    root_slot = vm->stack_top;
    *root_slot = root;
    vm->stack_top++;
    for (i = 0; i < string->length; ++i) {
        HValue byte = hvm_value_int((unsigned char)string->chars[i]);
        if (!hvm_array_push(vm, array, &byte)) {
            vm->stack_top = root_slot;
            return fail(vm, "bytes_of_string: out of memory");
        }
    }
    vm->stack_top = root_slot;
    *out = root;
    return true;
}

/* Binary file helpers use arrays of integer bytes and are filesystem opt-in.
 * The cap prevents a single native call from building an unbounded value. */
#define MAX_BYTE_FILE (1024u * 1024u)

NATIVE(lib_write_bytes) {
    const HStringObject* path = text(argv[0]);
    HArrayObject* bytes = object_of(argv[1], HOBJ_ARRAY);
    FILE* file;
    size_t i;
    bool ok = true;
    (void)argc;
    if (!path || !bytes) return fail(vm, "write_bytes: expected a path and an array of bytes");
    if (bytes->count > MAX_BYTE_FILE) return fail(vm, "write_bytes: byte array exceeds 1 MiB");
    for (i = 0; i < bytes->count; ++i) {
        if (bytes->items[i].tag != HVAL_INT || bytes->items[i].as.integer < 0 || bytes->items[i].as.integer > 255)
            return fail(vm, "write_bytes: each item must be an integer from 0 to 255");
    }
    file = fopen(path->chars, "wb");
    if (!file) return fail(vm, "write_bytes: cannot open the file");
    for (i = 0; ok && i < bytes->count; ++i) {
        unsigned char byte = (unsigned char)bytes->items[i].as.integer;
        ok = fwrite(&byte, 1, 1, file) == 1;
    }
    if (fclose(file) != 0 || !ok) return fail(vm, "write_bytes: write failed");
    *out = hvm_value_nil();
    return true;
}

NATIVE(lib_read_bytes) {
    const HStringObject* path = text(argv[0]);
    HArrayObject* bytes;
    HValue root;
    HValue* root_slot;
    FILE* file;
    size_t count = 0;
    int c;
    (void)argc;
    if (!path) return fail(vm, "read_bytes: the path must be a string");
    file = fopen(path->chars, "rb");
    if (!file) return fail(vm, "read_bytes: cannot open the file");
    bytes = hvm_array_new(vm);
    if (!bytes) { fclose(file); return fail(vm, "read_bytes: out of memory"); }
    if (vm->stack_top >= vm->stack + HVM_STACK_MAX) {
        fclose(file);
        return fail(vm, "read_bytes: VM stack is full");
    }
    root = hvm_value_object((HObject*)bytes);
    root_slot = vm->stack_top;
    *root_slot = root;
    vm->stack_top++;
    while ((c = fgetc(file)) != EOF) {
        HValue byte = hvm_value_int(c);
        if (++count > MAX_BYTE_FILE || !hvm_array_push(vm, bytes, &byte)) {
            vm->stack_top = root_slot;
            fclose(file);
            return fail(vm, count > MAX_BYTE_FILE ? "read_bytes: file exceeds 1 MiB" : "read_bytes: out of memory");
        }
    }
    if (ferror(file)) {
        vm->stack_top = root_slot;
        fclose(file);
        return fail(vm, "read_bytes: read failed");
    }
    fclose(file);
    vm->stack_top = root_slot;
    *out = root;
    return true;
}

/* json.c */
bool lib_json_parse(HVM* vm, int argc, const HValue* argv, HValue* out);
bool lib_json_stringify(HVM* vm, int argc, const HValue* argv, HValue* out);

/* tasks_natives.c */
bool lib_yield(HVM* vm, int argc, const HValue* argv, HValue* out);
bool lib_sleep(HVM* vm, int argc, const HValue* argv, HValue* out);
bool lib_wait_all(HVM* vm, int argc, const HValue* argv, HValue* out);

/* http.c */
bool lib_http_get(HVM* vm, int argc, const HValue* argv, HValue* out);
bool lib_http_post(HVM* vm, int argc, const HValue* argv, HValue* out);

#define HOSC_REGISTER(name, fn, arity) hvm_register_native(vm, name, arity, fn);

void hvm_register_stdlib(HVM* vm) {
    HOSC_LIBRARY(HOSC_REGISTER)
}

/* Opt-in: hosts that run untrusted scripts should not call this. */
void hvm_register_file_natives(HVM* vm) {
    if (vm) HOSC_FILE_LIBRARY(HOSC_REGISTER)
}

void hvm_register_network_natives(HVM* vm) {
    if (vm) HOSC_NETWORK_LIBRARY(HOSC_REGISTER)
}
