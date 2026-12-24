#include "hvm_object.h"

#include <stdlib.h>
#include <string.h>

#include "hvm_api.h"

static char* hvm_strdup_len(const char* chars, uint32_t length) {
    char* copy;

    copy = (char*)malloc(length + 1);
    if (!copy) {
        return NULL;
    }

    memcpy(copy, chars, length);
    copy[length] = '\0';
    return copy;
}

static uint32_t hvm_hash_string(const char* chars, uint32_t length) {
    uint32_t hash = 2166136261u;
    uint32_t i;

    for (i = 0; i < length; ++i) {
        hash ^= (uint8_t)chars[i];
        hash *= 16777619u;
    }
    return hash;
}

HStringObject* hvm_string_new(HVM* vm, const char* chars, uint32_t length) {
    HStringObject* string_object;
    size_t allocation_size;

    if (!vm || !chars || length == UINT32_MAX ||
        (size_t)length + 1 > (size_t)-1 - sizeof(HStringObject)) return NULL;

    string_object = (HStringObject*)hvm_allocate_object(vm, sizeof(HStringObject), HOBJ_STRING);
    if (!string_object) {
        return NULL;
    }

    allocation_size = sizeof(HStringObject) + (size_t)length + 1;
    if (!hvm_resize_object_charge(vm, (HObject*)string_object, allocation_size)) return NULL;

    string_object->length = length;
    string_object->chars = hvm_strdup_len(chars, length);
    string_object->hash = hvm_hash_string(chars, length);
    if (!string_object->chars) {
        (void)hvm_resize_object_charge(vm, (HObject*)string_object, sizeof(HStringObject));
        return NULL;
    }

    return string_object;
}

HNativeObject* hvm_native_new(HVM* vm, const char* name, int arity, HNativeFn fn) {
    HNativeObject* native_object;
    size_t name_len;

    if (!vm || !name) return NULL;
    name_len = strlen(name);
    if (name_len > UINT32_MAX || name_len > (size_t)-1 - sizeof(HNativeObject) - 1) return NULL;
    native_object = (HNativeObject*)hvm_allocate_object(vm, sizeof(HNativeObject), HOBJ_NATIVE);
    if (!native_object) {
        return NULL;
    }

    if (!hvm_resize_object_charge(vm, (HObject*)native_object,
        sizeof(HNativeObject) + name_len + 1)) return NULL;
    native_object->name = hvm_strdup_len(name, (uint32_t)name_len);
    if (!native_object->name) {
        (void)hvm_resize_object_charge(vm, (HObject*)native_object, sizeof(HNativeObject));
        return NULL;
    }
    native_object->arity = arity;
    native_object->fn = fn;
    return native_object;
}
