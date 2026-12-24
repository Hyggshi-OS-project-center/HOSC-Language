#ifndef HVM_OBJECT_H
#define HVM_OBJECT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct HVM;
struct HValue;

typedef bool (*HNativeFn)(struct HVM* vm, int argc, const struct HValue* argv, struct HValue* out_result);

typedef enum HObjectKind {
    HOBJ_STRING = 1,
    HOBJ_NATIVE = 2,
    HOBJ_ARRAY = 3,
    HOBJ_MAP = 4
} HObjectKind;

typedef struct HObject {
    HObjectKind kind;
    uint8_t marked;
    size_t allocation_bytes; /* object plus its owned backing allocations */
    struct HObject* next;
} HObject;

typedef struct HStringObject {
    HObject base;
    uint32_t length;
    uint32_t hash;
    char* chars;
} HStringObject;

typedef struct HNativeObject {
    HObject base;
    char* name;
    int arity;
    HNativeFn fn;
} HNativeObject;

typedef struct HArrayObject {
    HObject base;
    struct HValue* items;
    size_t count;
    size_t capacity;
    struct HArrayObject* gray_next; /* GC work list, avoids C recursion */
    uint8_t printing;               /* guards self-referencing arrays */
    uint32_t* slots;                /* maps only: pair number + 1, 0 = empty */
    size_t slot_count;              /* maps only: a power of two */
} HArrayObject;

struct HVM;

HArrayObject* hvm_array_new(struct HVM* vm);
bool hvm_array_push(struct HVM* vm, HArrayObject* array, const struct HValue* value);
HArrayObject* hvm_map_new(struct HVM* vm);
struct HValue* hvm_map_get(const HArrayObject* map, const HStringObject* key);
bool hvm_map_put(struct HVM* vm, HArrayObject* map, const struct HValue* key, const struct HValue* value);
bool hvm_resize_object_charge(struct HVM* vm, HObject* object, size_t new_size);
bool hvm_map_remove(HArrayObject* map, const HStringObject* key);
void* hvm_allocate_object(struct HVM* vm, size_t size, HObjectKind kind);
void hvm_free_object(HObject* object);
HStringObject* hvm_string_new(struct HVM* vm, const char* chars, uint32_t length);
HNativeObject* hvm_native_new(struct HVM* vm, const char* name, int arity, HNativeFn fn);
void hvm_free_all_objects(struct HVM* vm);
void hvm_collect_garbage(struct HVM* vm);

#endif
