#include "hvm_object.h"

#include <stdlib.h>
#include <string.h>

#include "hvm_api.h"

void* hvm_allocate_object(HVM* vm, size_t size, HObjectKind kind) {
    HObject* object;

    if (!vm || size < sizeof(HObject)) return NULL;
    if (size > vm->config.max_heap_bytes) {
        hvm_set_error(vm, "VM heap limit exceeded");
        return NULL;
    }
    if (vm->config.enable_gc && size > (size_t)-1 - vm->bytes_allocated) {
        hvm_collect_garbage(vm);
    }
    if (vm->config.enable_gc && vm->bytes_allocated + size > vm->gc_threshold) {
        hvm_collect_garbage(vm);
    }
    if (vm->bytes_allocated > vm->config.max_heap_bytes - size) {
        hvm_set_error(vm, "VM heap limit exceeded");
        return NULL;
    }

    object = (HObject*)calloc(1, size);
    if (!object) {
        return NULL;
    }

    object->kind = kind;
    object->marked = 0;
    object->allocation_bytes = size;
    object->next = vm->objects_head;
    vm->objects_head = object;
    if (size <= (size_t)-1 - vm->bytes_allocated) vm->bytes_allocated += size;
    return object;
}

bool hvm_resize_object_charge(HVM* vm, HObject* object, size_t new_size) {
    size_t old_size;
    if (!object) return false;
    old_size = object->allocation_bytes;
    if (!vm) return old_size == new_size;
    if (new_size > old_size) {
        size_t increase = new_size - old_size;
        if (increase > vm->config.max_heap_bytes ||
            vm->bytes_allocated > vm->config.max_heap_bytes - increase) {
            hvm_set_error(vm, "VM heap limit exceeded");
            return false;
        }
        vm->bytes_allocated += increase;
    } else {
        vm->bytes_allocated -= old_size - new_size;
    }
    object->allocation_bytes = new_size;
    return true;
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
        case HOBJ_MAP:
            free(((HArrayObject*)object)->items);
            free(((HArrayObject*)object)->slots);
            break;
        default:
            break;
    }

    free(object);
}

HArrayObject* hvm_array_new(HVM* vm) {
    return (HArrayObject*)hvm_allocate_object(vm, sizeof(HArrayObject), HOBJ_ARRAY);
}

bool hvm_array_push(HVM* vm, HArrayObject* array, const HValue* value) {
    if (array->count == array->capacity) {
        size_t capacity = array->capacity ? array->capacity * 2 : 8;
        size_t old_size = array->base.allocation_bytes;
        size_t new_size;
        HValue* items;
        if (capacity > (size_t)-1 / sizeof(HValue)) return false;
        if (capacity * sizeof(HValue) > (size_t)-1 - sizeof(HArrayObject) - array->slot_count * sizeof(uint32_t)) return false;
        new_size = sizeof(HArrayObject) + capacity * sizeof(HValue) + array->slot_count * sizeof(uint32_t);
        if (!hvm_resize_object_charge(vm, (HObject*)array, new_size)) return false;
        items = (HValue*)realloc(array->items, capacity * sizeof(HValue));
        if (!items) {
            (void)hvm_resize_object_charge(vm, (HObject*)array, old_size);
            return false;
        }
        array->items = items;
        array->capacity = capacity;
    }
    array->items[array->count++] = *value;
    return true;
}

HArrayObject* hvm_map_new(HVM* vm) {
    return (HArrayObject*)hvm_allocate_object(vm, sizeof(HArrayObject), HOBJ_MAP);
}

static uint32_t hvm_key_hash(const HStringObject* key) {
    uint32_t hash = 2166136261u; /* FNV-1a */
    uint32_t i;
    for (i = 0; i < key->length; ++i) hash = (hash ^ (uint8_t)key->chars[i]) * 16777619u;
    return hash;
}

/* The slot holding `key`, or the empty slot where it belongs. */
static size_t hvm_map_slot(const HArrayObject* map, const HStringObject* key) {
    size_t mask = map->slot_count - 1;
    size_t i = hvm_key_hash(key) & mask;
    while (map->slots[i]) {
        const HStringObject* other = (const HStringObject*)map->items[(size_t)(map->slots[i] - 1) * 2].as.object;
        if (other->length == key->length && memcmp(other->chars, key->chars, key->length) == 0) break;
        i = (i + 1) & mask;
    }
    return i;
}

static bool hvm_map_index(HVM* vm, HArrayObject* map, size_t slot_count) {
    uint32_t* slots = (uint32_t*)calloc(slot_count, sizeof(uint32_t));
    size_t pair;
    if (!slots) return false;
    if (slot_count > ((size_t)-1 - sizeof(HArrayObject) - map->capacity * sizeof(HValue)) / sizeof(uint32_t) ||
        !hvm_resize_object_charge(vm, (HObject*)map,
            sizeof(HArrayObject) + map->capacity * sizeof(HValue) + slot_count * sizeof(uint32_t))) {
        free(slots);
        return false;
    }
    free(map->slots);
    map->slots = slots;
    map->slot_count = slot_count;
    for (pair = 0; pair < map->count / 2; ++pair) {
        const HStringObject* key = (const HStringObject*)map->items[pair * 2].as.object;
        map->slots[hvm_map_slot(map, key)] = (uint32_t)(pair + 1);
    }
    return true;
}

HValue* hvm_map_get(const HArrayObject* map, const HStringObject* key) {
    size_t slot;
    if (!map->slot_count) return NULL;
    slot = hvm_map_slot(map, key);
    return map->slots[slot] ? &map->items[(size_t)(map->slots[slot] - 1) * 2 + 1] : NULL;
}

/* `key` must be a string value. */
bool hvm_map_put(HVM* vm, HArrayObject* map, const HValue* key, const HValue* value) {
    const HStringObject* name = (const HStringObject*)key->as.object;
    HValue* found = hvm_map_get(map, name);
    if (found) {
        *found = *value;
        return true;
    }
    /* Keep the index at most half full. */
    if (map->count + 2 > map->slot_count && !hvm_map_index(vm, map, map->slot_count ? map->slot_count * 2 : 8)) return false;
    if (!hvm_array_push(vm, map, key)) return false;
    if (!hvm_array_push(vm, map, value)) {
        --map->count;
        return false;
    }
    map->slots[hvm_map_slot(map, name)] = (uint32_t)(map->count / 2);
    return true;
}

bool hvm_map_remove(HArrayObject* map, const HStringObject* key) {
    HValue* found = hvm_map_get(map, key);
    size_t at;
    if (!found) return false;
    at = (size_t)(found - map->items) - 1;
    memmove(&map->items[at], &map->items[at + 2], (map->count - at - 2) * sizeof(HValue));
    map->count -= 2;
    if (!hvm_map_index(NULL, map, map->slot_count)) {
        /* The old index is now wrong; drop it rather than return bad values. */
        map->count = 0;
        memset(map->slots, 0, map->slot_count * sizeof(uint32_t));
    }
    return true;
}
