#include "hvm_object.h"

#include <stdlib.h>
#include <string.h>

#include "hvm_api.h"

void* hvm_allocate_object(HVM* vm, size_t size, HObjectKind kind) {
    HObject* object;

    if (!vm || size < sizeof(HObject)) return NULL;
    if (vm->config.enable_gc && size > (size_t)-1 - vm->bytes_allocated) {
        hvm_collect_garbage(vm);
    }
    if (vm->config.enable_gc && vm->bytes_allocated + size > vm->gc_threshold) {
        hvm_collect_garbage(vm);
    }

    object = (HObject*)calloc(1, size);
    if (!object) {
        return NULL;
    }

    object->kind = kind;
    object->marked = 0;
    object->next = vm->objects_head;
    vm->objects_head = object;
    if (size <= (size_t)-1 - vm->bytes_allocated) vm->bytes_allocated += size;
    return object;
}

void hvm_free_object(HObject* object) {
    if (!object) {
        return;
    }

    switch (object->kind) {
        case HOBJ_STRING:
            free(((HStringObject*)object)->chars);
            break;
        case HOBJ_NATIVE:
            free(((HNativeObject*)object)->name);
            break;
        case HOBJ_ARRAY:
            free(((HArrayObject*)object)->items);
            break;
        default:
            break;
    }

    free(object);
}

HArrayObject* hvm_array_new(HVM* vm) {
    return (HArrayObject*)hvm_allocate_object(vm, sizeof(HArrayObject), HOBJ_ARRAY);
}

bool hvm_array_push(HArrayObject* array, const HValue* value) {
    if (array->count == array->capacity) {
        size_t capacity = array->capacity ? array->capacity * 2 : 8;
        HValue* items;
        if (capacity > (size_t)-1 / sizeof(HValue)) return false;
        items = (HValue*)realloc(array->items, capacity * sizeof(HValue));
        if (!items) return false;
        array->items = items;
        array->capacity = capacity;
    }
    array->items[array->count++] = *value;
    return true;
}
