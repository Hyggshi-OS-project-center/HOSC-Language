/* json.parse and json.stringify (RFC 8259), written in C with no dependency. */
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hvm_api.h"

#define MAX_DEPTH 128
#define MAX_OUTPUT (16u * 1024u * 1024u)

typedef struct { char* data; size_t length, capacity; } Buffer;

static bool add(Buffer* b, const char* chars, size_t n) {
    if (n > MAX_OUTPUT - b->length) return false;
    if (b->length + n + 1 > b->capacity) {
        size_t capacity = (b->length + n + 1) * 2;
        char* data = (char*)realloc(b->data, capacity);
        if (!data) return false;
        b->data = data;
        b->capacity = capacity;
    }
    memcpy(b->data + b->length, chars, n);
    b->length += n;
    b->data[b->length] = '\0';
    return true;
}

/* ---- parsing. Every parsed value is left on the VM stack so the GC sees it. */

typedef struct {
    HVM* vm;
    const char* start;
    const char* at;
    const char* end;
    const char* error;
} Parser;

static bool bad(Parser* p, const char* why) {
    if (!p->error) p->error = why;
    return false;
}

static bool keep(Parser* p, HValue value) {
    if (p->vm->stack_top >= p->vm->stack + HVM_STACK_MAX) return bad(p, "stack overflow");
    *p->vm->stack_top++ = value;
    return true;
}

static void skip_space(Parser* p) {
    while (p->at < p->end && (*p->at == ' ' || *p->at == '\t' || *p->at == '\n' || *p->at == '\r')) ++p->at;
}

static bool take(Parser* p, char c) {
    skip_space(p);
    if (p->at < p->end && *p->at == c) { ++p->at; return true; }
    return false;
}

static int hex4(Parser* p) {
    int value = 0, i;
    for (i = 0; i < 4; ++i) {
        char c;
        if (p->at >= p->end) return -1;
        c = *p->at++;
        if (c >= '0' && c <= '9') value = value * 16 + (c - '0');
        else if (c >= 'a' && c <= 'f') value = value * 16 + (c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') value = value * 16 + (c - 'A' + 10);
        else return -1;
    }
    return value;
}

static bool add_code_point(Buffer* b, long c) {
    char u[4];
    size_t n;
    if (c < 0x80) { u[0] = (char)c; n = 1; }
    else if (c < 0x800) { u[0] = (char)(0xC0 | (c >> 6)); u[1] = (char)(0x80 | (c & 0x3F)); n = 2; }
    else if (c < 0x10000) {
        u[0] = (char)(0xE0 | (c >> 12)); u[1] = (char)(0x80 | ((c >> 6) & 0x3F));
        u[2] = (char)(0x80 | (c & 0x3F)); n = 3;
    } else {
        u[0] = (char)(0xF0 | (c >> 18)); u[1] = (char)(0x80 | ((c >> 12) & 0x3F));
        u[2] = (char)(0x80 | ((c >> 6) & 0x3F)); u[3] = (char)(0x80 | (c & 0x3F)); n = 4;
    }
    return add(b, u, n);
}

static bool parse_escape(Parser* p, Buffer* b) {
    static const char from[] = "\"\\/bfnrt", to[] = "\"\\/\b\f\n\r\t";
    const char* hit;
    long code;
    if (p->at >= p->end) return bad(p, "unterminated string");
    if (*p->at != 'u') {
        hit = *p->at ? strchr(from, *p->at) : NULL;
        if (!hit) return bad(p, "unknown escape");
        ++p->at;
        return add(b, &to[hit - from], 1) || bad(p, "string is too large");
    }
    ++p->at;
    code = hex4(p);
    if (code >= 0xD800 && code <= 0xDBFF) { /* surrogate pair */
        long low;
        if (p->end - p->at < 2 || p->at[0] != '\\' || p->at[1] != 'u') return bad(p, "unpaired surrogate");
        p->at += 2;
        low = hex4(p);
        if (low < 0xDC00 || low > 0xDFFF) return bad(p, "unpaired surrogate");
        code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
    } else if (code >= 0xDC00 && code <= 0xDFFF) {
        return bad(p, "unpaired surrogate");
    }
    if (code < 0) return bad(p, "bad \\u escape");
    if (code == 0) return bad(p, "\\u0000 is not supported"); /* strings end at NUL */
    return add_code_point(b, code) || bad(p, "string is too large");
}

/* Reads a string after its opening quote and pushes it. */
static bool parse_string(Parser* p) {
    Buffer b = {0};
    HStringObject* s;
    bool ok = true;
    for (;;) {
        unsigned char c;
        if (p->at >= p->end) { ok = bad(p, "unterminated string"); break; }
        c = (unsigned char)*p->at++;
        if (c == '"') break;
        if (c < 0x20) { ok = bad(p, "control character in string"); break; }
        if (c == '\\') ok = parse_escape(p, &b);
        else ok = add(&b, p->at - 1, 1) || bad(p, "string is too large");
        if (!ok) break;
    }
    if (ok) {
        s = hvm_string_new(p->vm, b.data ? b.data : "", (uint32_t)b.length);
        ok = s ? keep(p, hvm_value_object((HObject*)s)) : bad(p, "out of memory");
    }
    free(b.data);
    return ok;
}

static bool digits(Parser* p) {
    const char* from = p->at;
    while (p->at < p->end && *p->at >= '0' && *p->at <= '9') ++p->at;
    return p->at > from;
}

static bool parse_number(Parser* p) {
    const char* from = p->at;
    bool whole = true;
    if (p->at < p->end && *p->at == '-') ++p->at;
    if (p->at < p->end && *p->at == '0') ++p->at;
    else if (!digits(p)) return bad(p, "unexpected character");
    if (p->at < p->end && *p->at == '.') {
        whole = false;
        ++p->at;
        if (!digits(p)) return bad(p, "bad number");
    }
    if (p->at < p->end && (*p->at == 'e' || *p->at == 'E')) {
        whole = false;
        ++p->at;
        if (p->at < p->end && (*p->at == '+' || *p->at == '-')) ++p->at;
        if (!digits(p)) return bad(p, "bad number");
    }
    if (whole) {
        long long value;
        errno = 0;
        value = strtoll(from, NULL, 10);
        if (errno == 0) return keep(p, hvm_value_int(value));
    }
    {
        double value = strtod(from, NULL); /* too big for an int: use a float */
        if (!isfinite(value)) return bad(p, "number is out of range");
        return keep(p, hvm_value_float(value));
    }
}

static bool literal(Parser* p, const char* word, HValue value) {
    size_t n = strlen(word);
    if ((size_t)(p->end - p->at) < n || memcmp(p->at, word, n) != 0) return bad(p, "unexpected character");
    p->at += n;
    return keep(p, value);
}

static bool parse_value(Parser* p, int depth) {
    HVM* vm = p->vm;
    skip_space(p);
    if (p->at >= p->end) return bad(p, "unexpected end of text");
    if (depth > MAX_DEPTH) return bad(p, "too deeply nested");
    switch (*p->at) {
        case '"': ++p->at; return parse_string(p);
        case 't': return literal(p, "true", hvm_value_bool(true));
        case 'f': return literal(p, "false", hvm_value_bool(false));
        case 'n': return literal(p, "null", hvm_value_nil());
        case '[': {
            HArrayObject* array = hvm_array_new(vm);
            ++p->at;
            if (!array || !keep(p, hvm_value_object((HObject*)array))) return bad(p, "out of memory");
            if (take(p, ']')) return true;
            do {
                if (!parse_value(p, depth + 1)) return false;
                if (!hvm_array_push(vm, array, vm->stack_top - 1)) return bad(p, "out of memory");
                --vm->stack_top;
            } while (take(p, ','));
            return take(p, ']') || bad(p, "expected ',' or ']'");
        }
        case '{': {
            HArrayObject* map = hvm_map_new(vm);
            ++p->at;
            if (!map || !keep(p, hvm_value_object((HObject*)map))) return bad(p, "out of memory");
            if (take(p, '}')) return true;
            do {
                if (!take(p, '"')) return bad(p, "expected a key in double quotes");
                if (!parse_string(p)) return false;
                if (!take(p, ':')) return bad(p, "expected ':'");
                if (!parse_value(p, depth + 1)) return false;
                if (!hvm_map_put(vm, map, vm->stack_top - 2, vm->stack_top - 1)) return bad(p, "out of memory");
                vm->stack_top -= 2;
            } while (take(p, ','));
            return take(p, '}') || bad(p, "expected ',' or '}'");
        }
        default:
            return parse_number(p);
    }
}

bool lib_json_parse(HVM* vm, int argc, const HValue* argv, HValue* out) {
    HValue* base = vm->stack_top;
    const HStringObject* text;
    Parser p;
    bool ok;
    (void)argc;
    if (argv[0].tag != HVAL_OBJ || !argv[0].as.object || argv[0].as.object->kind != HOBJ_STRING) {
        hvm_set_error(vm, "json.parse: expected a string");
        return false;
    }
    text = (const HStringObject*)argv[0].as.object;
    p.vm = vm;
    p.start = p.at = text->chars;
    p.end = text->chars + text->length;
    p.error = NULL;
    ok = parse_value(&p, 0);
    if (ok) {
        skip_space(&p);
        if (p.at != p.end) ok = bad(&p, "extra text after the value");
    }
    if (ok) {
        *out = vm->stack_top[-1];
    } else {
        char message[160];
        snprintf(message, sizeof(message), "json.parse: %s at byte %u", p.error ? p.error : "invalid text",
                 (unsigned)(p.at - p.start));
        hvm_set_error(vm, message);
    }
    vm->stack_top = base;
    return ok;
}

/* ---- writing */

static bool write_string(Buffer* b, const HStringObject* s) {
    uint32_t i;
    bool ok = add(b, "\"", 1);
    for (i = 0; ok && i < s->length; ++i) {
        unsigned char c = (unsigned char)s->chars[i];
        char escaped[8];
        if (c == '"') ok = add(b, "\\\"", 2);
        else if (c == '\\') ok = add(b, "\\\\", 2);
        else if (c == '\n') ok = add(b, "\\n", 2);
        else if (c == '\r') ok = add(b, "\\r", 2);
        else if (c == '\t') ok = add(b, "\\t", 2);
        else if (c < 0x20) { snprintf(escaped, sizeof(escaped), "\\u%04x", c); ok = add(b, escaped, 6); }
        else ok = add(b, s->chars + i, 1);
    }
    return ok && add(b, "\"", 1);
}

/* Returns NULL on success, otherwise the reason. */
static const char* write_value(Buffer* b, HValue v, int depth) {
    static const char* const too_large = "the result is too large";
    char number[40];
    if (v.tag == HVAL_NIL) return add(b, "null", 4) ? NULL : too_large;
    if (v.tag == HVAL_BOOL) return add(b, v.as.boolean ? "true" : "false", v.as.boolean ? 4 : 5) ? NULL : too_large;
    if (v.tag == HVAL_INT) {
        snprintf(number, sizeof(number), "%lld", (long long)v.as.integer);
        return add(b, number, strlen(number)) ? NULL : too_large;
    }
    if (v.tag == HVAL_FLOAT) {
        if (!isfinite(v.as.floating)) return "NaN and infinity cannot be written";
        snprintf(number, sizeof(number), "%.17g", v.as.floating);
        if (!strpbrk(number, ".eE")) strcat(number, ".0"); /* stays a float when read back */
        return add(b, number, strlen(number)) ? NULL : too_large;
    }
    if (v.tag == HVAL_OBJ && v.as.object && v.as.object->kind == HOBJ_STRING)
        return write_string(b, (const HStringObject*)v.as.object) ? NULL : too_large;
    if (v.tag == HVAL_OBJ && v.as.object &&
        (v.as.object->kind == HOBJ_ARRAY || v.as.object->kind == HOBJ_MAP)) {
        HArrayObject* a = (HArrayObject*)v.as.object;
        bool map = v.as.object->kind == HOBJ_MAP;
        const char* error = NULL;
        size_t i;
        if (a->printing) return "a value contains itself";
        if (depth >= MAX_DEPTH) return "too deeply nested";
        if (!add(b, map ? "{" : "[", 1)) return too_large;
        a->printing = 1;
        for (i = 0; !error && i < a->count; ++i) {
            if (i && !add(b, map && i % 2 ? ":" : ",", 1)) error = too_large;
            else error = write_value(b, a->items[i], depth + 1);
        }
        a->printing = 0;
        if (error) return error;
        return add(b, map ? "}" : "]", 1) ? NULL : too_large;
    }
    return "this value cannot be written";
}

bool lib_json_stringify(HVM* vm, int argc, const HValue* argv, HValue* out) {
    Buffer b = {0};
    HStringObject* s;
    const char* error;
    (void)argc;
    error = write_value(&b, argv[0], 0);
    if (error) {
        char message[128];
        snprintf(message, sizeof(message), "json.stringify: %s", error);
        hvm_set_error(vm, message);
        free(b.data);
        return false;
    }
    s = hvm_string_new(vm, b.data, (uint32_t)b.length);
    free(b.data);
    if (!s) { hvm_set_error(vm, "json.stringify: out of memory"); return false; }
    *out = hvm_value_object((HObject*)s);
    return true;
}
