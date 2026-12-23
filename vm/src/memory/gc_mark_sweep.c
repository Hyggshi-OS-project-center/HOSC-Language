#include "hvm_object.h"

#include "hvm_api.h"

static void hvm_mark_object(HObject* object, HArrayObject** gray) {
    if (!object || object->marked) return;
    object->marked = 1;
    if (object->kind == HOBJ_ARRAY || object->kind == HOBJ_MAP) {
        ((HArrayObject*)object)->gray_next = *gray;
        *gray = (HArrayObject*)object;
    }
}

static void hvm_mark_value(HValue value, HArrayObject** gray) {
    if (value.tag == HVAL_OBJ) hvm_mark_object(value.as.object, gray);
}

static void hvm_mark_task_value(HValue value, void* gray) {
    hvm_mark_value(value, (HArrayObject**)gray);
}

static void hvm_mark_roots(HVM* vm) {
    HArrayObject* gray = NULL;
    HValue* slot;
    size_t i;

    for (slot = vm->stack; slot < vm->stack_top; ++slot) hvm_mark_value(*slot, &gray);
    hvm_each_task_value(vm, hvm_mark_task_value, &gray);
    /* Native functions are VM roots even when their values are not on the stack. */
    for (i = 0; i < vm->native_count; ++i) {
        if (vm->natives[i].object) hvm_mark_object((HObject*)vm->natives[i].object, &gray);
    }
    while (gray) {
        HArrayObject* array = gray;
        gray = array->gray_next;
        for (i = 0; i < array->count; ++i) hvm_mark_value(array->items[i], &gray);
    }
}

static void hvm_sweep(HVM* vm) {
    HObject** object = &vm->objects_head;
    size_t live_bytes = 0;

    while (*object) {
        HObject* current = *object;
        if (!current->marked) {
            *object = current->next;
            hvm_free_object(current);
        } else {
            current->marked = 0;
            switch (current->kind) {
                case HOBJ_STRING: live_bytes += sizeof(HStringObject); break;
                case HOBJ_NATIVE: live_bytes += sizeof(HNativeObject); break;
                case HOBJ_MAP:
                case HOBJ_ARRAY: live_bytes += sizeof(HArrayObject); break;
                default: break;
            }
            object = &current->next;
        }
    }
    vm->bytes_allocated = live_bytes;
    vm->gc_threshold = live_bytes > (size_t)-1 / 2 ? (size_t)-1 : live_bytes * 2;
    if (vm->gc_threshold < 1024 * 1024) vm->gc_threshold = 1024 * 1024;
}

void hvm_collect_garbage(HVM* vm) {
    if (!vm) return;
    hvm_mark_roots(vm);
    hvm_sweep(vm);
}

void hvm_free_all_objects(HVM* vm) {
    HObject* object;
    HObject* next;

    object = vm->objects_head;
    while (object) {
        next = object->next;
        hvm_free_object(object);
        object = next;
    }
    vm->objects_head = NULL;
    vm->bytes_allocated = 0;
}
