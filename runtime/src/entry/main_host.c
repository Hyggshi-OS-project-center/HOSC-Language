#include "hosc_runtime_api.h"

#include <stdio.h>
#include <string.h>

int main(int argc, char** argv) {
    HoscRuntimeOptions options = {false, true, false, false, 0, 0};
    const char* path = NULL;
    int i;
    for (i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--allow-files") == 0) {
            options.allow_files = true;
        } else if (!path) {
            path = argv[i];
        } else {
            fprintf(stderr, "unexpected argument: %s\n", argv[i]);
            return 1;
        }
    }
    if (!path) {
        fputs("usage: hvm_host <file.hbc> [--allow-files]\n", stderr);
        return 1;
    }
    return hosc_runtime_run_file(path, &options);
}
