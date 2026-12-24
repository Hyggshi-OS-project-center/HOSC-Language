#ifndef HVM_API_H
#define HVM_API_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "hosc_bytecode.h"
#include "hvm_loader.h"
#include "hvm_object.h"
#include "hvm_value.h"

#define HVM_STACK_MAX 1024
#define HVM_FRAMES_MAX 256
#define HVM_HANDLERS_MAX 64

/* One active try block. */
typedef struct HHandler {
    int frame_count;
    HValue* stack_top;
    const uint8_t* ip;
} HHandler;

typedef struct HCallFrame {
    const HBCFunction* function;
    const uint8_t* code_base;
    const uint8_t* ip;
    HValue* slots;
} HCallFrame;

typedef struct HNativeRegistryEntry {
    HNativeObject* object;
} HNativeRegistryEntry;

typedef struct HVMConfig {
    bool enable_gc;
    bool enable_trace;
    uint64_t max_instructions_per_run; /* zero selects the safe default */
    size_t max_heap_bytes;             /* zero selects the safe default */
} HVMConfig;

#define HVM_DEFAULT_INSTRUCTION_LIMIT UINT64_C(10000000)
#define HVM_DEFAULT_HEAP_LIMIT ((size_t)64 * 1024 * 1024)

#define HVM_TASKS_MAX 1000

struct HVM;

/* Work a task is waiting for, such as an HTTP request. */
typedef struct HPending {
    bool (*ready)(void* state);
    bool (*finish)(struct HVM* vm, void* state, HValue* result);
    void (*cancel)(void* state); /* always called once, to free the state */
    void* state;
} HPending;

typedef struct HTaskState {
    double wake_at;
    bool wait_all;
    bool is_main;
    HPending pending;
} HTaskState;

typedef struct HTask HTask;

typedef struct HVM {
    HValue stack[HVM_STACK_MAX];
    HValue* stack_top;

    HCallFrame frames[HVM_FRAMES_MAX];
    int frame_count;

    const HBytecode* loaded_bc;

    HNativeRegistryEntry* natives;
    size_t native_count;
    size_t native_capacity;

    HObject* objects_head;
    size_t bytes_allocated;
    size_t gc_threshold;
    uint64_t instructions_executed;

    HVMConfig config;
    char last_error[256];

    HHandler handlers[HVM_HANDLERS_MAX];
    int handler_count;
    HValue thrown;     /* value of the pending 'throw' */
    bool has_thrown;

    HTaskState task;       /* the running task */
    HTask* tasks;          /* suspended tasks, oldest first */
    int task_count;        /* spawned tasks still alive */
    bool switch_requested;
} HVM;

HVM* hvm_create(const HVMConfig* config);
void hvm_destroy(HVM* vm);
bool hvm_register_native(HVM* vm, const char* name, int arity, HNativeFn fn);
bool hvm_load_bytecode(HVM* vm, const HBytecode* bc);
int hvm_execute(HVM* vm, const HBytecode* bc);
int hvm_execute_entry(HVM* vm);
bool hvm_validate_bytecode(HVM* vm, const HBytecode* bc);
const char* hvm_last_error(HVM* vm);

uint16_t hvm_read_u16(const uint8_t* ip);
void hvm_set_error(HVM* vm, const char* message);
bool hvm_push_frame(HVM* vm, uint32_t function_index, int argc, HValue* slots);
void hvm_pop_frame(HVM* vm);
int hvm_interpret_loop(HVM* vm);
bool hvm_spawn(HVM* vm, int argc);
bool hvm_schedule(HVM* vm, bool finished);
void hvm_free_tasks(HVM* vm);
void hvm_sleep(HVM* vm, double ms);
double hvm_now_ms(void);
void hvm_each_task_value(HVM* vm, void (*visit)(HValue value, void* context), void* context);
HNativeObject* hvm_lookup_native(HVM* vm, const char* name);
void hvm_register_builtin_natives(HVM* vm);
void hvm_register_stdlib(HVM* vm);
void hvm_register_file_natives(HVM* vm);
void hvm_register_network_natives(HVM* vm);

#endif
