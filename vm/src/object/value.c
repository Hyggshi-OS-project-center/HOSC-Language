#include "hvm_value.h"

#include <stdio.h>
#include <string.h>

#include "hvm_object.h"

HValue hvm_value_nil(void) {
    HValue value;
    value.tag = HVAL_NIL;
    return value;
}

HValue hvm_value_bool(bool boolean) {
    HValue value;
    value.tag = HVAL_BOOL;
    value.as.boolean = boolean;
    return value;
}

HValue hvm_value_int(int64_t integer) {
    HValue value;
    value.tag = HVAL_INT;
    value.as.integer = integer;
    return value;
}

HValue hvm_value_float(double floating) {
    HValue value;
    value.tag = HVAL_FLOAT;
    value.as.floating = floating;
    return value;
}

HValue hvm_value_object(HObject* object) {
    HValue value;
    value.tag = HVAL_OBJ;
    value.as.object = object;
    return value;
}

bool hvm_value_is_truthy(HValue value) {
    switch (value.tag) {
        case HVAL_NIL: return false;
        case HVAL_BOOL: return value.as.boolean;
        default: return true;
    }
}

bool hvm_value_equals(HValue left, HValue right) {
    if (left.tag != right.tag) {
        return false;
    }

    switch (left.tag) {
        case HVAL_NIL: return true;
        case HVAL_BOOL: return left.as.boolean == right.as.boolean;
        case HVAL_INT: return left.as.integer == right.as.integer;
        case HVAL_FLOAT: return left.as.floating == right.as.floating;
        case HVAL_OBJ:
            if (left.as.object && right.as.object &&
                left.as.object->kind == HOBJ_STRING && right.as.object->kind == HOBJ_STRING) {
                const HStringObject* a = (const HStringObject*)left.as.object;
                const HStringObject* b = (const HStringObject*)right.as.object;
                return a->length == b->length && memcmp(a->chars, b->chars, a->length) == 0;
            }
            return left.as.object == right.as.object;
        default: return false;
    }
}

static void hvm_print_item(HValue item, int depth);

static void hvm_print_array(HArrayObject* array, int depth) {
    size_t i;
    int is_map = array->base.kind == HOBJ_MAP;
    if (array->printing || depth > 32) { fputs(is_map ? "{...}" : "[...]", stdout); return; }
    array->printing = 1;
    fputc(is_map ? '{' : '[', stdout);
    for (i = 0; i < array->count; ++i) {
        if (i) fputs(is_map && i % 2 ? ": " : ", ", stdout);
        hvm_print_item(array->items[i], depth);
    }
    fputc(is_map ? '}' : ']', stdout);
    array->printing = 0;
}

static void hvm_print_item(HValue item, int depth) {
    if (item.tag == HVAL_OBJ && item.as.object &&
        (item.as.object->kind == HOBJ_ARRAY || item.as.object->kind == HOBJ_MAP)) {
        hvm_print_array((HArrayObject*)item.as.object, depth + 1);
    } else if (item.tag == HVAL_OBJ && item.as.object && item.as.object->kind == HOBJ_STRING) {
        printf("\"%s\"", ((HStringObject*)item.as.object)->chars);
    } else {
        hvm_value_print(item);
    }
}

void hvm_value_print(HValue value) {
    switch (value.tag) {
        case HVAL_NIL:
            fputs("nil", stdout);
            break;
        case HVAL_BOOL:
            fputs(value.as.boolean ? "true" : "false", stdout);
            break;
        case HVAL_INT:
            fprintf(stdout, "%lld", (long long)value.as.integer);
            break;
        case HVAL_FLOAT:
            fprintf(stdout, "%f", value.as.floating);
            break;
        case HVAL_OBJ:
            if (value.as.object && value.as.object->kind == HOBJ_STRING) {
                fputs(((HStringObject*)value.as.object)->chars, stdout);
            } else if (value.as.object && value.as.object->kind == HOBJ_NATIVE) {
                fprintf(stdout, "<native:%s>", ((HNativeObject*)value.as.object)->name);
            } else if (value.as.object && (value.as.object->kind == HOBJ_ARRAY || value.as.object->kind == HOBJ_MAP)) {
                hvm_print_array((HArrayObject*)value.as.object, 0);
            } else {
                fputs("<object>", stdout);
            }
            break;
        default:
            fputs("<unknown>", stdout);
            break;
    }
}
