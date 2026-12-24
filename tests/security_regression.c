#include "hvm_api.h"
#include "hvm_loader.h"
#include "hvm_object.h"
#include "hosc_compiler_api.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int expect_true(int condition, const char* message) {
    if (!condition) {
        fprintf(stderr, "FAIL: %s\n", message);
        return 1;
    }
    return 0;
}

static HBytecode make_base_bytecode(HBCString* strings, HBCFunction* functions, uint8_t* code, size_t code_size) {
    HBytecode bc;
    hbytecode_init(&bc);
    bc.entry_function_index = 0;
    bc.string_count = 1;
    bc.strings = strings;
    bc.function_count = 1;
    bc.functions = functions;
    bc.code_size = code_size;
    bc.code = code;
    return bc;
}

static int test_valid_nil_return(void) {
    HVM* vm;
    int rc;
    HBCString strings[] = {
        {4u, "main"},
    };
    uint8_t code[] = {
        OP_NIL,
        OP_RETURN,
    };
    HBCFunction functions[] = {
        {0u, 0u, 1u, 1u, 0u, 0u, (uint32_t)sizeof(code)},
    };
    HBytecode bc = make_base_bytecode(strings, functions, code, sizeof(code));

    vm = hvm_create(NULL);
    if (!vm) {
        fputs("FAIL: failed to create VM\n", stderr);
        return 1;
    }

    rc = hvm_execute(vm, &bc);
    hvm_destroy(vm);
    return expect_true(rc == 0, "valid bytecode should execute");
}

static int test_invalid_function_code_range(void) {
    HVM* vm;
    int rc;
    HBCString strings[] = {
        {4u, "main"},
    };
    uint8_t code[] = {
        OP_HALT,
    };
    HBCFunction functions[] = {
        {0u, 0u, 1u, 1u, 0u, 1u, 1u},
    };
    HBytecode bc = make_base_bytecode(strings, functions, code, sizeof(code));

    vm = hvm_create(NULL);
    if (!vm) {
        fputs("FAIL: failed to create VM\n", stderr);
        return 1;
    }

    rc = hvm_execute(vm, &bc);
    hvm_destroy(vm);
    return expect_true(rc != 0, "invalid function code range should be rejected");
}

static int test_instruction_budget_stops_infinite_loop(void) {
    HVMConfig config = {true, false, 32, 4096};
    HVM* vm;
    uint8_t code[] = {OP_JUMP, 0, 0};
    HBCString strings[] = {{4u, "main"}};
    HBCFunction functions[] = {{0u, 0u, 1u, 1u, 0u, 0u, (uint32_t)sizeof(code)}};
    HBytecode bc = make_base_bytecode(strings, functions, code, sizeof(code));
    int rc;

    vm = hvm_create(&config);
    if (!vm) return expect_true(0, "VM should be created for instruction budget test");
    rc = hvm_execute(vm, &bc);
    if (rc == 0) return expect_true(0, "infinite loop must not return successfully");
    rc = strcmp(hvm_last_error(vm), "instruction limit exceeded") == 0;
    hvm_destroy(vm);
    return expect_true(rc, "VM should stop at the configured instruction budget");
}

static int test_invalid_jump_target_is_rejected(void) {
    HVM* vm;
    uint8_t code[] = {OP_JUMP, 7, 0, OP_NIL, OP_RETURN};
    HBCString strings[] = {{4u, "main"}};
    HBCFunction functions[] = {{0u, 0u, 1u, 1u, 0u, 0u, (uint32_t)sizeof(code)}};
    HBytecode bc = make_base_bytecode(strings, functions, code, sizeof(code));
    int rc;

    vm = hvm_create(NULL);
    if (!vm) return expect_true(0, "VM should be created for jump validation test");
    rc = hvm_execute(vm, &bc);
    hvm_destroy(vm);
    return expect_true(rc != 0, "out-of-range jump targets should be rejected before execution");
}

static int test_jump_into_operand_is_rejected(void) {
    HVM* vm;
    uint8_t code[] = {OP_JUMP, 1, 0, OP_NIL, OP_RETURN};
    HBCString strings[] = {{4u, "main"}};
    HBCFunction functions[] = {{0u, 0u, 1u, 1u, 0u, 0u, (uint32_t)sizeof(code)}};
    HBytecode bc = make_base_bytecode(strings, functions, code, sizeof(code));
    int rc;

    vm = hvm_create(NULL);
    if (!vm) return expect_true(0, "VM should be created for instruction boundary test");
    rc = hvm_execute(vm, &bc);
    hvm_destroy(vm);
    return expect_true(rc != 0, "jump targets must land on instruction boundaries");
}

static int test_heap_limit_stops_object_growth(void) {
    HVMConfig config = {true, false, 1000, 4096};
    HVM* vm = hvm_create(&config);
    size_t count = 0;
    int ok;

    if (!vm) return expect_true(0, "VM should be created for heap limit test");
    while (count < HVM_STACK_MAX) {
        HStringObject* value = hvm_string_new(vm, "rooted", 6);
        if (!value) break;
        vm->stack[count++] = hvm_value_object((HObject*)value);
        vm->stack_top = vm->stack + count;
    }
    ok = count > 0 && count < HVM_STACK_MAX &&
         strcmp(hvm_last_error(vm), "VM heap limit exceeded") == 0;
    hvm_destroy(vm);
    return expect_true(ok, "VM should reject heap object growth beyond its configured limit");
}

static int test_network_natives_require_explicit_opt_in(void) {
    HVM* vm = hvm_create(NULL);
    int ok;
    if (!vm) return expect_true(0, "VM should be created for network permission test");
    ok = hvm_lookup_native(vm, "http.get") == NULL && hvm_lookup_native(vm, "read_file") == NULL;
    hvm_register_network_natives(vm);
    hvm_register_file_natives(vm);
    ok = ok && hvm_lookup_native(vm, "http.get") != NULL && hvm_lookup_native(vm, "read_file") != NULL;
    hvm_destroy(vm);
    return expect_true(ok, "filesystem and HTTP natives should be unavailable until the host opts in");
}

static int test_stack_overflow_is_reported(void) {
    HVM* vm;
    int rc;
    size_t i;
    size_t code_size = HVM_STACK_MAX + 1u;
    uint8_t* code = (uint8_t*)calloc(code_size, sizeof(uint8_t));
    HBCString strings[] = {
        {4u, "main"},
    };
    HBCFunction functions[] = {
        {0u, 0u, 1u, HVM_STACK_MAX, 0u, 0u, (uint32_t)code_size},
    };
    HBytecode bc;

    if (!code) {
        fputs("FAIL: failed to allocate stack overflow test code\n", stderr);
        return 1;
    }
    for (i = 0; i < code_size; ++i) {
        code[i] = OP_TRUE;
    }
    bc = make_base_bytecode(strings, functions, code, code_size);

    vm = hvm_create(NULL);
    if (!vm) {
        free(code);
        fputs("FAIL: failed to create VM\n", stderr);
        return 1;
    }

    rc = hvm_execute(vm, &bc);
    hvm_destroy(vm);
    free(code);
    return expect_true(rc != 0, "stack overflow bytecode should fail safely");
}

static int test_loader_rejects_truncated_string(void) {
    const char* path = "security_regression_bad.hbc";
    HBCFileHeader header;
    HBytecode bytecode;
    char error_message[128];
    FILE* file;
    int ok;

    memset(&header, 0, sizeof(header));
    memcpy(header.magic, HBC_MAGIC, 4);
    header.version_major = HBC_VERSION_MAJOR;
    header.version_minor = HBC_VERSION_MINOR;
    header.string_count = 1u;
    header.function_count = 1u;
    header.entry_function_index = 0u;

    file = fopen(path, "wb");
    if (!file) {
        fputs("FAIL: failed to create malformed bytecode fixture\n", stderr);
        return 1;
    }
    if (fwrite(&header, sizeof(header), 1, file) != 1) {
        fclose(file);
        remove(path);
        fputs("FAIL: failed to write malformed bytecode fixture\n", stderr);
        return 1;
    }
    fclose(file);

    ok = hvm_bytecode_load_file(path, &bytecode, error_message, sizeof(error_message));
    remove(path);
    if (ok) {
        hbytecode_free(&bytecode);
    }
    return expect_true(!ok, "truncated string table should be rejected by loader");
}

#include "parser.h"

static int test_parser_depth_limit(void) {
    char source[2048];
    int i;
    int depth = 300;
    ASTNode *ast;

    for (i = 0; i < depth; i++) {
        source[i] = '(';
    }
    source[depth] = '1';
    for (i = 0; i < depth; i++) {
        source[depth + 1 + i] = ')';
    }
    source[depth * 2 + 1] = '\0';

    ast = parser_parse(source);
    if (ast) {
        free_ast(ast);
        return expect_true(0, "deeply nested syntax should be rejected by parser depth limit");
    }
    return expect_true(parser_get_last_error() != NULL, "parser should set error diagnostic on max depth limit");
}

static int test_gc_preserves_roots_and_reclaims_garbage(void) {
    HVM* vm = hvm_create(NULL);
    HStringObject* rooted;
    HStringObject* garbage;
    size_t baseline;
    int ok;

    if (!vm) return expect_true(0, "VM should be created for GC test");
    baseline = vm->bytes_allocated;
    rooted = hvm_string_new(vm, "root", 4);
    garbage = hvm_string_new(vm, "garbage", 7);
    if (!rooted || !garbage) {
        hvm_destroy(vm);
        return expect_true(0, "GC test strings should be allocated");
    }

    vm->stack[0] = hvm_value_object((HObject*)rooted);
    vm->stack_top = vm->stack + 1;
    hvm_collect_garbage(vm);
    ok = vm->objects_head != NULL &&
         vm->bytes_allocated == baseline + sizeof(HStringObject) + sizeof("root");
    vm->stack_top = vm->stack;
    hvm_collect_garbage(vm);
    ok = ok && vm->bytes_allocated == baseline;
    hvm_destroy(vm);
    return expect_true(ok, "GC should retain stack roots and reclaim unreachable objects");
}

static int test_gc_accounts_array_backing_storage(void) {
    HVM* vm = hvm_create(NULL);
    HArrayObject* array;
    HValue value = hvm_value_int(7);
    size_t baseline;
    size_t retained;
    int ok;
    size_t i;

    if (!vm) return expect_true(0, "VM should be created for array GC test");
    baseline = vm->bytes_allocated;
    array = hvm_array_new(vm);
    if (!array) { hvm_destroy(vm); return expect_true(0, "array should be allocated"); }
    vm->stack[0] = hvm_value_object((HObject*)array);
    vm->stack_top = vm->stack + 1;
    for (i = 0; i < 20; ++i) {
        if (!hvm_array_push(vm, array, &value)) {
            hvm_destroy(vm);
            return expect_true(0, "array backing storage should grow under the default heap budget");
        }
    }
    retained = vm->bytes_allocated;
    hvm_collect_garbage(vm);
    ok = retained > baseline + sizeof(HArrayObject) && vm->bytes_allocated == retained;
    vm->stack_top = vm->stack;
    hvm_collect_garbage(vm);
    ok = ok && vm->bytes_allocated == baseline;
    hvm_destroy(vm);
    return expect_true(ok, "GC should account for and release array backing storage");
}

static int test_compiler_memory_length_and_lexer_diagnostic(void) {
    static const char valid_source[] = "package main\nfunc main() { print(1) }";
    static const char invalid_source[] = "func main() {\n print(\"unfinished\n}";
    HoscCompileOptions options = {NULL, NULL, false, true};
    HoscCompileResult result;
    int ok;

    result = hosc_compile_memory("memory.hosc", valid_source, sizeof(valid_source) - 1, &options);
    ok = result.success && result.bytecode != NULL;
    hosc_compile_result_free(&result);
    if (!ok) return expect_true(0, "compiler should honor an exact non-null-terminated source length");

    result = hosc_compile_memory("memory.hosc", invalid_source, sizeof(invalid_source) - 1, &options);
    ok = !result.success && result.diagnostics && result.diagnostics->count == 1 &&
         strcmp(result.diagnostics->items[0].code, "H101") == 0 &&
         result.diagnostics->items[0].span.line == 2;
    hosc_compile_result_free(&result);
    return expect_true(ok, "lexer failures should become located H101 diagnostics");
}

static int test_browser_native_is_part_of_hosc_language(void) {
    static const char source[] = "package main\nfunc main() { browser.open(\"https://example.com\") }";
    HoscCompileOptions options = {NULL, NULL, false, true};
    HoscCompileResult result = hosc_compile_memory("browser.hosc", source, sizeof(source) - 1, &options);
    int ok = result.success && result.bytecode != NULL;
    hosc_compile_result_free(&result);
    return expect_true(ok, "browser.open should compile as a HOSC standard native");
}

static int test_import_resolution_and_duplicate_imports(void) {
    const char* entry_path = "security_regression_import_main.hosc";
    const char* module_path = "security_regression_import_lib.hosc";
    FILE* entry = fopen(entry_path, "wb");
    FILE* module = NULL;
    HoscCompileOptions options = {NULL, NULL, false, true};
    HoscCompileResult result;
    int ok = 0;

    if (!entry) return expect_true(0, "import entry fixture should be created");
    module = fopen(module_path, "wb");
    if (!module) { fclose(entry); remove(entry_path); return expect_true(0, "import module fixture should be created"); }
    fputs("import \"security_regression_import_lib.hosc\"\nimport \"security_regression_import_lib.hosc\"\npackage main\nfunc main() { helper() }\n", entry);
    fputs("package lib\nfunc helper() { return }\n", module);
    fclose(entry);
    fclose(module);

    result = hosc_compile_file(entry_path, &options);
    ok = result.success && result.bytecode && result.bytecode->function_count == 2;
    hosc_compile_result_free(&result);
    remove(entry_path);
    remove(module_path);
    return expect_true(ok, "imports should resolve relative to the source and load each module once");
}

int main(void) {
    int failures = 0;
    failures += test_valid_nil_return();
    failures += test_invalid_function_code_range();
    failures += test_instruction_budget_stops_infinite_loop();
    failures += test_invalid_jump_target_is_rejected();
    failures += test_jump_into_operand_is_rejected();
    failures += test_heap_limit_stops_object_growth();
    failures += test_network_natives_require_explicit_opt_in();
    failures += test_stack_overflow_is_reported();
    failures += test_loader_rejects_truncated_string();
    failures += test_parser_depth_limit();
    failures += test_gc_preserves_roots_and_reclaims_garbage();
    failures += test_gc_accounts_array_backing_storage();
    failures += test_compiler_memory_length_and_lexer_diagnostic();
    failures += test_browser_native_is_part_of_hosc_language();
    failures += test_import_resolution_and_duplicate_imports();
    return failures == 0 ? 0 : 1;
}
