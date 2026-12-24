#ifndef HOSC_RUNTIME_API_H
#define HOSC_RUNTIME_API_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "hosc_bytecode.h"

typedef struct HoscRuntimeOptions {
    bool trace;
    bool enable_gc;
    bool allow_files; /* read_file, write_file, file_exists */
    bool allow_network; /* http.get, http.post; opt in explicitly */
    uint64_t max_instructions_per_run; /* zero selects the HVM default */
    size_t max_heap_bytes;             /* zero selects the HVM default */
} HoscRuntimeOptions;

int hosc_runtime_run_file(const char* path, const HoscRuntimeOptions* options);
int hosc_runtime_run_bytecode(const HBytecode* bc, const HoscRuntimeOptions* options);

#endif
