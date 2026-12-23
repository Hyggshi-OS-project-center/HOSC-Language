/*
 * Cooperative tasks on one OS thread. The running task uses the VM's own stack
 * and frames; a suspended task keeps a copy, restored to the same addresses, so
 * pointers into the stack stay valid.
 */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#include <time.h>
#else
#include <windows.h>
#endif
#include <stdlib.h>
#include <string.h>

#include "hvm_api.h"

struct HTask {
    struct HTask* next;
    HValue* stack;
    size_t stack_size;
    HCallFrame* frames;
    int frame_count;
    HHandler* handlers;
    int handler_count;
    HTaskState state;
};

double hvm_now_ms(void) {
#ifdef _WIN32
    return (double)GetTickCount64();
#else
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec * 1000.0 + (double)t.tv_nsec / 1e6;
#endif
}

static void pause_ms(double ms) {
    if (ms <= 0) return;
#ifdef _WIN32
    Sleep((DWORD)(ms + 0.5));
#else
    {
        struct timespec t;
        t.tv_sec = (time_t)(ms / 1000.0);
        t.tv_nsec = (long)((ms - (double)t.tv_sec * 1000.0) * 1e6);
        nanosleep(&t, NULL);
    }
#endif
}

static void free_task(HTask* task) {
    if (!task) return;
    if (task->state.pending.state) task->state.pending.cancel(task->state.pending.state);
    free(task->stack);
    free(task->frames);
    free(task->handlers);
    free(task);
}

/* Copies the running task out of the VM. */
static HTask* save(HVM* vm) {
    HTask* task = (HTask*)calloc(1, sizeof(HTask));
    if (!task) return NULL;
    task->stack_size = (size_t)(vm->stack_top - vm->stack);
    task->frame_count = vm->frame_count;
    task->handler_count = vm->handler_count;
    task->stack = (HValue*)malloc((task->stack_size + 1) * sizeof(HValue));
    task->frames = (HCallFrame*)malloc((size_t)(task->frame_count + 1) * sizeof(HCallFrame));
    task->handlers = (HHandler*)malloc((size_t)(task->handler_count + 1) * sizeof(HHandler));
    if (!task->stack || !task->frames || !task->handlers) {
        free_task(task);
        return NULL;
    }
    memcpy(task->stack, vm->stack, task->stack_size * sizeof(HValue));
    memcpy(task->frames, vm->frames, (size_t)task->frame_count * sizeof(HCallFrame));
    memcpy(task->handlers, vm->handlers, (size_t)task->handler_count * sizeof(HHandler));
    task->state = vm->task;
    return task;
}

/* Makes `task` the running one and frees the copy. */
static void restore(HVM* vm, HTask* task) {
    memcpy(vm->stack, task->stack, task->stack_size * sizeof(HValue));
    vm->stack_top = vm->stack + task->stack_size;
    memcpy(vm->frames, task->frames, (size_t)task->frame_count * sizeof(HCallFrame));
    vm->frame_count = task->frame_count;
    memcpy(vm->handlers, task->handlers, (size_t)task->handler_count * sizeof(HHandler));
    vm->handler_count = task->handler_count;
    vm->task = task->state;
    memset(&task->state, 0, sizeof(task->state)); /* the VM owns it now */
    free_task(task);
}

static void enqueue(HVM* vm, HTask* task) {
    HTask** end = &vm->tasks;
    while (*end) end = &(*end)->next;
    task->next = NULL;
    *end = task;
}

/* Stack on entry: [..., function, argument 1, ..., argument n]. */
bool hvm_spawn(HVM* vm, int argc) {
    HValue values[256];
    HTask* current;
    HTask* child = NULL;
    HValue callee;
    if (argc < 0 || argc > 255 || vm->stack_top - vm->stack < argc + 1) {
        hvm_set_error(vm, "spawn: bad call");
        return false;
    }
    if (vm->task_count >= HVM_TASKS_MAX) {
        hvm_set_error(vm, "too many tasks");
        return false;
    }
    callee = vm->stack_top[-argc - 1];
    if (callee.tag != HVAL_INT || callee.as.integer < 0 || (uint64_t)callee.as.integer >= vm->loaded_bc->function_count ||
        vm->loaded_bc->functions[callee.as.integer].arity != (uint16_t)argc) {
        hvm_set_error(vm, "spawn needs a function and matching arguments");
        return false;
    }
    memcpy(values, vm->stack_top - argc - 1, (size_t)(argc + 1) * sizeof(HValue));
    vm->stack_top -= argc + 1;
    current = save(vm);
    if (current) {
        /* Build the new task in the empty VM, save it, then put the caller back. */
        vm->frame_count = vm->handler_count = 0;
        memset(&vm->task, 0, sizeof(vm->task));
        memcpy(vm->stack, values, (size_t)(argc + 1) * sizeof(HValue));
        vm->stack_top = vm->stack + argc + 1;
        if (hvm_push_frame(vm, (uint32_t)callee.as.integer, argc, vm->stack)) child = save(vm);
        restore(vm, current);
    }
    if (!child) {
        hvm_set_error(vm, "spawn: out of memory");
        return false;
    }
    enqueue(vm, child);
    ++vm->task_count;
    return true;
}

static bool is_ready(const HVM* vm, const HTaskState* s, double now) {
    if (s->wait_all && vm->task_count > 0) return false; /* only the main task waits */
    if (s->wake_at > now) return false;
    return !s->pending.state || s->pending.ready(s->pending.state);
}

/*
 * Called between instructions. `finished` means the running task has returned.
 * Returns false with an error set if the resumed task's pending work failed.
 */
bool hvm_schedule(HVM* vm, bool finished) {
    vm->switch_requested = false;
    if (finished) {
        --vm->task_count;
    } else {
        HTask* current;
        if (!vm->tasks) {
            current = NULL; /* nothing else to run: just wait in place */
        } else if ((current = save(vm)) != NULL) {
            memset(&vm->task, 0, sizeof(vm->task));
            enqueue(vm, current);
        }
    }

    for (;;) {
        double now = hvm_now_ms();
        double soonest = now + 5.0; /* poll pending work at least this often */
        HTask** link;
        if (!vm->tasks) {
            if (is_ready(vm, &vm->task, now)) break;
            if (vm->task.wake_at > now && !vm->task.pending.state) soonest = vm->task.wake_at;
        } else {
            for (link = &vm->tasks; *link; link = &(*link)->next) {
                if (is_ready(vm, &(*link)->state, now)) {
                    HTask* next = *link;
                    *link = next->next;
                    restore(vm, next);
                    goto chosen;
                }
                if ((*link)->state.wake_at > now && (*link)->state.wake_at < soonest) soonest = (*link)->state.wake_at;
            }
        }
        pause_ms(soonest - now);
    }

chosen:
    vm->task.wake_at = 0;
    vm->task.wait_all = false;
    if (vm->task.pending.state) {
        /* The call that started the work left a placeholder on top of the stack. */
        HPending pending = vm->task.pending;
        bool ok;
        memset(&vm->task.pending, 0, sizeof(vm->task.pending));
        ok = pending.finish(vm, pending.state, vm->stack_top - 1);
        pending.cancel(pending.state);
        return ok;
    }
    return true;
}

void hvm_free_tasks(HVM* vm) {
    while (vm->tasks) {
        HTask* next = vm->tasks->next;
        free_task(vm->tasks);
        vm->tasks = next;
    }
    if (vm->task.pending.state) vm->task.pending.cancel(vm->task.pending.state);
    memset(&vm->task, 0, sizeof(vm->task));
    vm->task.is_main = true;
    vm->task_count = 0;
    vm->switch_requested = false;
}

/* Values held by suspended tasks are garbage collection roots. */
void hvm_each_task_value(HVM* vm, void (*visit)(HValue value, void* context), void* context) {
    HTask* task;
    size_t i;
    for (task = vm->tasks; task; task = task->next) {
        for (i = 0; i < task->stack_size; ++i) visit(task->stack[i], context);
    }
}

void hvm_sleep(HVM* vm, double ms) {
    vm->task.wake_at = hvm_now_ms() + (ms > 0 ? ms : 0);
    vm->switch_requested = true;
}
