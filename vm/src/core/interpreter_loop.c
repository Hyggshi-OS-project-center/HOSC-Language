#include "hvm_api.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static size_t hvm_stack_count(const HVM* vm) {
    return (size_t)(vm->stack_top - vm->stack);
}

static bool hvm_push(HVM* vm, HValue value) {
    if (hvm_stack_count(vm) >= HVM_STACK_MAX) {
        hvm_set_error(vm, "stack overflow");
        return false;
    }
    *vm->stack_top++ = value;
    return true;
}

static bool hvm_pop(HVM* vm, HValue* out_value) {
    if (hvm_stack_count(vm) == 0) {
        hvm_set_error(vm, "stack underflow");
        return false;
    }
    --vm->stack_top;
    if (out_value) {
        *out_value = *vm->stack_top;
    }
    return true;
}

static bool hvm_peek(HVM* vm, int distance, HValue* out_value) {
    if (distance < 0 || hvm_stack_count(vm) <= (size_t)distance) {
        hvm_set_error(vm, "stack access out of range");
        return false;
    }
    if (out_value) {
        *out_value = vm->stack_top[-1 - distance];
    }
    return true;
}

static bool hvm_read_operand_u16(HVM* vm, HCallFrame* frame, const uint8_t* code_end, uint16_t* out_operand) {
    if ((size_t)(code_end - frame->ip) < 2) {
        hvm_set_error(vm, "truncated bytecode operand");
        return false;
    }
    *out_operand = hvm_read_u16(frame->ip);
    frame->ip += 2;
    return true;
}

static bool hvm_is_number(HValue v) { return v.tag == HVAL_INT || v.tag == HVAL_FLOAT; }
static double hvm_as_double(HValue v) { return v.tag == HVAL_INT ? (double)v.as.integer : v.as.floating; }

static bool hvm_arithmetic(HVM* vm, HOpcode op, HValue left, HValue right, HValue* out) {
    if (!hvm_is_number(left) || !hvm_is_number(right)) {
        hvm_set_error(vm, "arithmetic requires numbers");
        return false;
    }
    if ((op == OP_DIV || op == OP_MOD) && hvm_as_double(right) == 0.0) {
        hvm_set_error(vm, "division by zero");
        return false;
    }
    if (left.tag == HVAL_INT && right.tag == HVAL_INT) {
        int64_t a = left.as.integer, b = right.as.integer;
        if (op == OP_SUB) *out = hvm_value_int(a - b);
        else if (op == OP_MUL) *out = hvm_value_int(a * b);
        else if (b == -1) *out = hvm_value_int(op == OP_DIV ? (int64_t)(0u - (uint64_t)a) : 0);
        else *out = hvm_value_int(op == OP_DIV ? a / b : a % b);
        return true;
    }
    if (op == OP_MOD) {
        hvm_set_error(vm, "% requires integers");
        return false;
    }
    {
        double a = hvm_as_double(left), b = hvm_as_double(right);
        *out = hvm_value_float(op == OP_SUB ? a - b : op == OP_MUL ? a * b : a / b);
    }
    return true;
}

static bool hvm_concat_values(HVM* vm, HValue left, HValue right, HValue* out) {
    char left_buf[64], right_buf[64];
    const char *left_text = left_buf, *right_text = right_buf;
    size_t left_len, right_len;
    char* combined;
    HStringObject* string;
    if (left.tag == HVAL_OBJ && left.as.object && left.as.object->kind == HOBJ_STRING) left_text = ((HStringObject*)left.as.object)->chars;
    else if (left.tag == HVAL_INT) snprintf(left_buf, sizeof(left_buf), "%lld", (long long)left.as.integer);
    else if (left.tag == HVAL_FLOAT) snprintf(left_buf, sizeof(left_buf), "%g", left.as.floating);
    else return false;
    if (right.tag == HVAL_OBJ && right.as.object && right.as.object->kind == HOBJ_STRING) right_text = ((HStringObject*)right.as.object)->chars;
    else if (right.tag == HVAL_INT) snprintf(right_buf, sizeof(right_buf), "%lld", (long long)right.as.integer);
    else if (right.tag == HVAL_FLOAT) snprintf(right_buf, sizeof(right_buf), "%g", right.as.floating);
    else return false;
    left_len = strlen(left_text); right_len = strlen(right_text);
    combined = (char*)malloc(left_len + right_len + 1);
    if (!combined) return false;
    memcpy(combined, left_text, left_len);
    memcpy(combined + left_len, right_text, right_len + 1);
    string = hvm_string_new(vm, combined, (uint32_t)(left_len + right_len));
    free(combined);
    if (!string) return false;
    *out = hvm_value_object((HObject*)string);
    return true;
}

static int hvm_find_function_index(HVM* vm, const char* name) {
    uint32_t i;

    if (!vm || !vm->loaded_bc || !name) {
        return -1;
    }

    for (i = 0; i < vm->loaded_bc->function_count; ++i) {
        const HBCFunction* function = &vm->loaded_bc->functions[i];
        if (function->name_string_index >= vm->loaded_bc->string_count) {
            continue;
        }
        if (strcmp(vm->loaded_bc->strings[function->name_string_index].bytes, name) == 0) {
            return (int)i;
        }
    }

    return -1;
}

static bool hvm_call_value(HVM* vm, HValue callee, int argc) {
    HValue result;
    HNativeObject* native_object;
    HValue* argv;

    if (argc < 0 || hvm_stack_count(vm) < (size_t)argc + 1) {
        hvm_set_error(vm, "call stack operands missing");
        return false;
    }

    if (callee.tag == HVAL_INT) {
        uint32_t function_index;
        const HBCFunction* function;
        HValue* slots;

        if (callee.as.integer < 0 || (uint64_t)callee.as.integer >= vm->loaded_bc->function_count) {
            hvm_set_error(vm, "invalid function call target");
            return false;
        }

        function_index = (uint32_t)callee.as.integer;
        function = &vm->loaded_bc->functions[function_index];
        if (function->arity != (uint16_t)argc) {
            hvm_set_error(vm, "function arity mismatch");
            return false;
        }

        slots = vm->stack_top - argc - 1;
        return hvm_push_frame(vm, function_index, argc, slots);
    }

    if (callee.tag != HVAL_OBJ || !callee.as.object || callee.as.object->kind != HOBJ_NATIVE) {
        hvm_set_error(vm, "attempted to call a non-callable value");
        return false;
    }

    native_object = (HNativeObject*)callee.as.object;
    if (native_object->arity >= 0 && native_object->arity != argc) {
        hvm_set_error(vm, "native function arity mismatch");
        return false;
    }

    argv = vm->stack_top - argc;
    if (!native_object->fn(vm, argc, argv, &result)) {
        if (hvm_last_error(vm)[0] == '\0') {
            hvm_set_error(vm, "native function call failed");
        }
        return false;
    }

    vm->stack_top -= (ptrdiff_t)(argc + 1);
    return hvm_push(vm, result);
}

static int hvm_run_until_error(HVM* vm) {
    HCallFrame* frame;
    const uint8_t* code_end;

    while (vm->frame_count > 0) {
        frame = &vm->frames[vm->frame_count - 1];
        code_end = frame->code_base + frame->function->code_size;

        while (frame->ip < code_end) {
            if (vm->switch_requested) return 2;
            if (vm->instructions_executed >= vm->config.max_instructions_per_run) {
                hvm_set_error(vm, "instruction limit exceeded");
                return 1;
            }
            ++vm->instructions_executed;
            HOpcode opcode = (HOpcode)(*frame->ip++);
            uint16_t operand;
            HValue value;
            const HBCGlobalSymbol* global_symbol;
            const char* global_name;
            HNativeObject* native_object;

            switch (opcode) {
                case OP_CONSTANT:
                    if (!hvm_read_operand_u16(vm, frame, code_end, &operand)) {
                        return 1;
                    }
                    if (operand >= vm->loaded_bc->constant_count) {
                        hvm_set_error(vm, "constant index out of range");
                        return 1;
                    }
                    switch (vm->loaded_bc->constants[operand].tag) {
                        case HBC_CONST_STRING: {
                            uint32_t string_index = vm->loaded_bc->constants[operand].as.string_index;
                            HBCString constant_string;
                            HStringObject* object;
                            if (string_index >= vm->loaded_bc->string_count) {
                                hvm_set_error(vm, "string constant index out of range");
                                return 1;
                            }
                            constant_string = vm->loaded_bc->strings[string_index];
                            object = hvm_string_new(vm, constant_string.bytes, constant_string.length);
                            if (!object) {
                                hvm_set_error(vm, "failed to allocate string constant");
                                return 1;
                            }
                            if (!hvm_push(vm, hvm_value_object((HObject*)object))) {
                                return 1;
                            }
                            break;
                        }
                        case HBC_CONST_INT:
                            if (!hvm_push(vm, hvm_value_int(vm->loaded_bc->constants[operand].as.int_value))) {
                                return 1;
                            }
                            break;
                        case HBC_CONST_FLOAT:
                            if (!hvm_push(vm, hvm_value_float(vm->loaded_bc->constants[operand].as.float_value))) {
                                return 1;
                            }
                            break;
                        default:
                            hvm_set_error(vm, "unsupported constant tag");
                            return 1;
                    }
                    break;

                case OP_GET_GLOBAL:
                    if (!hvm_read_operand_u16(vm, frame, code_end, &operand)) {
                        return 1;
                    }
                    if (operand >= vm->loaded_bc->global_count) {
                        hvm_set_error(vm, "global index out of range");
                        return 1;
                    }
                    global_symbol = &vm->loaded_bc->globals[operand];
                    if (global_symbol->name_string_index >= vm->loaded_bc->string_count) {
                        hvm_set_error(vm, "global name index out of range");
                        return 1;
                    }
                    global_name = vm->loaded_bc->strings[global_symbol->name_string_index].bytes;
                    native_object = hvm_find_function_index(vm, global_name) < 0 ? hvm_lookup_native(vm, global_name) : NULL;
                    if (native_object) {
                        if (!hvm_push(vm, hvm_value_object((HObject*)native_object))) {
                            return 1;
                        }
                    } else {
                        int function_index = hvm_find_function_index(vm, global_name);
                        if (function_index < 0) {
                            hvm_set_error(vm, "unknown global symbol");
                            return 1;
                        }
                        if (!hvm_push(vm, hvm_value_int(function_index))) {
                            return 1;
                        }
                    }
                    break;

                case OP_GET_LOCAL:
                    if (!hvm_read_operand_u16(vm, frame, code_end, &operand)) {
                        return 1;
                    }
                    if (operand >= frame->function->local_count) {
                        hvm_set_error(vm, "local index out of range");
                        return 1;
                    }
                    if (!hvm_push(vm, frame->slots[operand])) {
                        return 1;
                    }
                    break;

                case OP_SET_LOCAL:
                    if (!hvm_read_operand_u16(vm, frame, code_end, &operand)) {
                        return 1;
                    }
                    if (operand >= frame->function->local_count) {
                        hvm_set_error(vm, "local index out of range");
                        return 1;
                    }
                    if (!hvm_peek(vm, 0, &value)) {
                        return 1;
                    }
                    frame->slots[operand] = value;
                    break;

                case OP_TRUE:
                    if (!hvm_push(vm, hvm_value_bool(true))) {
                        return 1;
                    }
                    break;

                case OP_FALSE:
                    if (!hvm_push(vm, hvm_value_bool(false))) {
                        return 1;
                    }
                    break;

                case OP_ADD: {
                    HValue right;
                    HValue left;
                    if (!hvm_pop(vm, &right) || !hvm_pop(vm, &left)) {
                        return 1;
                    }
                    if (left.tag == HVAL_INT && right.tag == HVAL_INT) {
                        if (!hvm_push(vm, hvm_value_int(left.as.integer + right.as.integer))) {
                            return 1;
                        }
                    } else if (hvm_is_number(left) && hvm_is_number(right)) {
                        if (!hvm_push(vm, hvm_value_float(hvm_as_double(left) + hvm_as_double(right)))) return 1;
                    } else if (hvm_concat_values(vm, left, right, &value)) {
                        if (!hvm_push(vm, value)) return 1;
                    } else {
                        hvm_set_error(vm, "ADD requires numbers, or a string with a string/number");
                        return 1;
                    }
                    break;
                }

                case OP_SUB:
                case OP_MUL:
                case OP_DIV:
                case OP_MOD: {
                    HValue right;
                    HValue left;
                    if (!hvm_pop(vm, &right) || !hvm_pop(vm, &left) ||
                        !hvm_arithmetic(vm, opcode, left, right, &value) || !hvm_push(vm, value)) {
                        return 1;
                    }
                    break;
                }

                case OP_TRY: {
                    HHandler* handler;
                    if (!hvm_read_operand_u16(vm, frame, code_end, &operand)) return 1;
                    if (vm->handler_count >= HVM_HANDLERS_MAX) {
                        hvm_set_error(vm, "too many nested try blocks");
                        return 1;
                    }
                    handler = &vm->handlers[vm->handler_count++];
                    handler->frame_count = vm->frame_count;
                    handler->stack_top = vm->stack_top;
                    handler->ip = frame->code_base + operand;
                    break;
                }

                case OP_END_TRY:
                    if (vm->handler_count) --vm->handler_count;
                    break;

                case OP_THROW: {
                    char message[256];
                    if (!hvm_pop(vm, &value)) return 1;
                    if (value.tag == HVAL_OBJ && value.as.object && value.as.object->kind == HOBJ_STRING)
                        snprintf(message, sizeof(message), "uncaught error: %s", ((HStringObject*)value.as.object)->chars);
                    else if (value.tag == HVAL_INT)
                        snprintf(message, sizeof(message), "uncaught error: %lld", (long long)value.as.integer);
                    else
                        snprintf(message, sizeof(message), "uncaught error");
                    hvm_set_error(vm, message);
                    vm->thrown = value;
                    vm->has_thrown = true;
                    return 1;
                }

                case OP_SPAWN:
                    if (!hvm_read_operand_u16(vm, frame, code_end, &operand)) return 1;
                    if (!hvm_spawn(vm, (int)operand)) return 1;
                    frame = &vm->frames[vm->frame_count - 1];
                    break;

                case OP_ARRAY: {
                    HArrayObject* array = hvm_array_new(vm);
                    if (!array) { hvm_set_error(vm, "failed to allocate array"); return 1; }
                    if (!hvm_push(vm, hvm_value_object((HObject*)array))) return 1;
                    break;
                }

                case OP_MAP: {
                    HArrayObject* map = hvm_map_new(vm);
                    if (!map) { hvm_set_error(vm, "failed to allocate map"); return 1; }
                    if (!hvm_push(vm, hvm_value_object((HObject*)map))) return 1;
                    break;
                }

                case OP_APPEND:
                case OP_MAP_PUT:
                case OP_GET_INDEX:
                case OP_SET_INDEX: {
                    HValue item, index, target;
                    HArrayObject* array;
                    bool is_map;
                    if (opcode != OP_GET_INDEX && !hvm_pop(vm, &item)) return 1;
                    if (opcode != OP_APPEND && !hvm_pop(vm, &index)) return 1;
                    if (!hvm_pop(vm, &target)) return 1;
                    if (target.tag != HVAL_OBJ || !target.as.object ||
                        (target.as.object->kind != HOBJ_ARRAY && target.as.object->kind != HOBJ_MAP)) {
                        hvm_set_error(vm, "only arrays and maps can be indexed");
                        return 1;
                    }
                    array = (HArrayObject*)target.as.object;
                    is_map = target.as.object->kind == HOBJ_MAP;
                    if (opcode == OP_APPEND) {
                        if (is_map || !hvm_array_push(vm, array, &item)) { hvm_set_error(vm, "cannot append"); return 1; }
                        if (!hvm_push(vm, target)) return 1;
                        break;
                    }
                    if (is_map) {
                        HValue* found;
                        const HStringObject* key;
                        if (index.tag != HVAL_OBJ || !index.as.object || index.as.object->kind != HOBJ_STRING) {
                            hvm_set_error(vm, "a map key must be a string");
                            return 1;
                        }
                        key = (const HStringObject*)index.as.object;
                        if (opcode != OP_GET_INDEX) {
                            if (!hvm_map_put(vm, array, &index, &item)) { hvm_set_error(vm, "out of memory"); return 1; }
                            if (opcode == OP_MAP_PUT && !hvm_push(vm, target)) return 1;
                            break;
                        }
                        found = hvm_map_get(array, key);
                        if (!found) {
                            char message[256];
                            snprintf(message, sizeof(message), "the map has no key \"%.200s\"", key->chars);
                            hvm_set_error(vm, message);
                            return 1;
                        }
                        if (!hvm_push(vm, *found)) return 1;
                        break;
                    }
                    if (opcode == OP_MAP_PUT) { hvm_set_error(vm, "invalid map literal"); return 1; }
                    if (index.tag != HVAL_INT || index.as.integer < 0 || (uint64_t)index.as.integer >= array->count) {
                        hvm_set_error(vm, "array index out of range or not an int");
                        return 1;
                    }
                    if (opcode == OP_SET_INDEX) array->items[index.as.integer] = item;
                    else if (!hvm_push(vm, array->items[index.as.integer])) return 1;
                    break;
                }

                case OP_LT: {
                    HValue right;
                    HValue left;
                    if (!hvm_pop(vm, &right) || !hvm_pop(vm, &left)) {
                        return 1;
                    }
                    if (left.tag == HVAL_INT && right.tag == HVAL_INT) {
                        if (!hvm_push(vm, hvm_value_bool(left.as.integer < right.as.integer))) return 1;
                    } else if (left.tag == HVAL_FLOAT && right.tag == HVAL_FLOAT) {
                        if (!hvm_push(vm, hvm_value_bool(left.as.floating < right.as.floating))) return 1;
                    } else if (left.tag == HVAL_INT && right.tag == HVAL_FLOAT) {
                        if (!hvm_push(vm, hvm_value_bool((double)left.as.integer < right.as.floating))) return 1;
                    } else if (left.tag == HVAL_FLOAT && right.tag == HVAL_INT) {
                        if (!hvm_push(vm, hvm_value_bool(left.as.floating < (double)right.as.integer))) return 1;
                    } else {
                        hvm_set_error(vm, "LT currently supports numbers only");
                        return 1;
                    }
                    break;
                }

                case OP_LE: {
                    HValue right;
                    HValue left;
                    if (!hvm_pop(vm, &right) || !hvm_pop(vm, &left)) {
                        return 1;
                    }
                    if (left.tag == HVAL_INT && right.tag == HVAL_INT) {
                        if (!hvm_push(vm, hvm_value_bool(left.as.integer <= right.as.integer))) return 1;
                    } else if (left.tag == HVAL_FLOAT && right.tag == HVAL_FLOAT) {
                        if (!hvm_push(vm, hvm_value_bool(left.as.floating <= right.as.floating))) return 1;
                    } else if (left.tag == HVAL_INT && right.tag == HVAL_FLOAT) {
                        if (!hvm_push(vm, hvm_value_bool((double)left.as.integer <= right.as.floating))) return 1;
                    } else if (left.tag == HVAL_FLOAT && right.tag == HVAL_INT) {
                        if (!hvm_push(vm, hvm_value_bool(left.as.floating <= (double)right.as.integer))) return 1;
                    } else {
                        hvm_set_error(vm, "LE currently supports numbers only");
                        return 1;
                    }
                    break;
                }

                case OP_GT: {
                    HValue right;
                    HValue left;
                    if (!hvm_pop(vm, &right) || !hvm_pop(vm, &left)) {
                        return 1;
                    }
                    if (left.tag == HVAL_INT && right.tag == HVAL_INT) {
                        if (!hvm_push(vm, hvm_value_bool(left.as.integer > right.as.integer))) return 1;
                    } else if (left.tag == HVAL_FLOAT && right.tag == HVAL_FLOAT) {
                        if (!hvm_push(vm, hvm_value_bool(left.as.floating > right.as.floating))) return 1;
                    } else if (left.tag == HVAL_INT && right.tag == HVAL_FLOAT) {
                        if (!hvm_push(vm, hvm_value_bool((double)left.as.integer > right.as.floating))) return 1;
                    } else if (left.tag == HVAL_FLOAT && right.tag == HVAL_INT) {
                        if (!hvm_push(vm, hvm_value_bool(left.as.floating > (double)right.as.integer))) return 1;
                    } else {
                        hvm_set_error(vm, "GT currently supports numbers only");
                        return 1;
                    }
                    break;
                }

                case OP_GE: {
                    HValue right;
                    HValue left;
                    if (!hvm_pop(vm, &right) || !hvm_pop(vm, &left)) {
                        return 1;
                    }
                    if (left.tag == HVAL_INT && right.tag == HVAL_INT) {
                        if (!hvm_push(vm, hvm_value_bool(left.as.integer >= right.as.integer))) return 1;
                    } else if (left.tag == HVAL_FLOAT && right.tag == HVAL_FLOAT) {
                        if (!hvm_push(vm, hvm_value_bool(left.as.floating >= right.as.floating))) return 1;
                    } else if (left.tag == HVAL_INT && right.tag == HVAL_FLOAT) {
                        if (!hvm_push(vm, hvm_value_bool((double)left.as.integer >= right.as.floating))) return 1;
                    } else if (left.tag == HVAL_FLOAT && right.tag == HVAL_INT) {
                        if (!hvm_push(vm, hvm_value_bool(left.as.floating >= (double)right.as.integer))) return 1;
                    } else {
                        hvm_set_error(vm, "GE currently supports numbers only");
                        return 1;
                    }
                    break;
                }

                case OP_EQ: {
                    HValue right;
                    HValue left;
                    if (!hvm_pop(vm, &right) || !hvm_pop(vm, &left)) {
                        return 1;
                    }
                    if (!hvm_push(vm, hvm_value_bool(hvm_value_equals(left, right)))) {
                        return 1;
                    }
                    break;
                }

                case OP_NE: {
                    HValue right;
                    HValue left;
                    if (!hvm_pop(vm, &right) || !hvm_pop(vm, &left)) {
                        return 1;
                    }
                    if (!hvm_push(vm, hvm_value_bool(!hvm_value_equals(left, right)))) {
                        return 1;
                    }
                    break;
                }

                case OP_JUMP:
                    if (!hvm_read_operand_u16(vm, frame, code_end, &operand) || operand >= frame->function->code_size) return 1;
                    frame->ip = frame->code_base + operand;
                    break;

                case OP_JUMP_IF_FALSE:
                    if (!hvm_read_operand_u16(vm, frame, code_end, &operand) || !hvm_pop(vm, &value)) return 1;
                    if (!hvm_value_is_truthy(value)) {
                        if (operand >= frame->function->code_size) { hvm_set_error(vm, "jump target out of range"); return 1; }
                        frame->ip = frame->code_base + operand;
                    }
                    break;

                case OP_NOT:
                    if (!hvm_pop(vm, &value)) {
                        return 1;
                    }
                    if (!hvm_push(vm, hvm_value_bool(!hvm_value_is_truthy(value)))) {
                        return 1;
                    }
                    break;

                case OP_NEGATE:
                    if (!hvm_pop(vm, &value)) {
                        return 1;
                    }
                    if (!hvm_is_number(value)) {
                        hvm_set_error(vm, "NEGATE requires a number");
                        return 1;
                    }
                    if (!hvm_push(vm, value.tag == HVAL_INT ? hvm_value_int(-value.as.integer)
                                                            : hvm_value_float(-value.as.floating))) {
                        return 1;
                    }
                    break;

                case OP_CALL:
                    if (!hvm_read_operand_u16(vm, frame, code_end, &operand)) {
                        return 1;
                    }
                    if (!hvm_peek(vm, (int)operand, &value)) {
                        return 1;
                    }
                    if (!hvm_call_value(vm, value, (int)operand)) {
                        return 1;
                    }
                    frame = &vm->frames[vm->frame_count - 1];
                    code_end = frame->code_base + frame->function->code_size;
                    break;

                case OP_POP:
                    if (!hvm_pop(vm, NULL)) {
                        return 1;
                    }
                    break;

                case OP_NIL:
                    if (!hvm_push(vm, hvm_value_nil())) {
                        return 1;
                    }
                    break;

                case OP_RETURN:
                    if (!hvm_pop(vm, &value)) {
                        return 1;
                    }
                    {
                        HValue* slots = frame->slots;
                        hvm_pop_frame(vm);
                        vm->stack_top = slots;
                    }
                    /* Leaving a function discards its open try blocks. */
                    while (vm->handler_count && vm->handlers[vm->handler_count - 1].frame_count > vm->frame_count) {
                        --vm->handler_count;
                    }
                    if (vm->frame_count == 0) {
                        (void)value;
                        /* The program ends with main; a spawned task just ends. */
                        if (!vm->task.is_main) return 3;
                        return 0;
                    }
                    if (!hvm_push(vm, value)) {
                        return 1;
                    }
                    frame = &vm->frames[vm->frame_count - 1];
                    code_end = frame->code_base + frame->function->code_size;
                    break;

                case OP_HALT:
                    return 0;

                default:
                    hvm_set_error(vm, "unsupported opcode in bootstrap VM");
                    return 1;
            }
        }
    }

    return 0;
}
/* Appends "(at file:line in name)" to the message of an uncaught error. */
static void hvm_add_location(HVM* vm) {
    const HBytecode* bc = vm->loaded_bc;
    const HCallFrame* frame;
    size_t offset, length;
    const char* file = "";
    const char* name = "?";
    uint32_t name_index;
    if (vm->frame_count == 0 || !bc->lines) return;
    frame = &vm->frames[vm->frame_count - 1];
    offset = (size_t)(frame->ip - bc->code);
    if (offset == 0 || offset > bc->code_size) return;
    --offset;
    if (bc->line_files && bc->line_files[offset] < bc->file_count) file = bc->files[bc->line_files[offset]];
    name_index = frame->function->name_string_index;
    if (name_index < bc->string_count) name = bc->strings[name_index].bytes;
    length = strlen(vm->last_error);
    snprintf(vm->last_error + length, sizeof(vm->last_error) - length, "\n  at %s%sline %u, in %s()",
             file, *file ? ", " : "", (unsigned)bc->lines[offset], name);
}

/* Runs the program; an error inside a try block resumes at its catch. */
int hvm_interpret_loop(HVM* vm) {
    for (;;) {
        HHandler handler;
        HValue caught;
        int code = hvm_run_until_error(vm);
        if (code == 0) return 0;
        if (code == 2 || code == 3) {
            if (hvm_schedule(vm, code == 3)) continue;
            /* The resumed task's request failed: handle it in that task. */
        }
        if (vm->handler_count == 0) {
            hvm_add_location(vm);
            return code;
        }
        handler = vm->handlers[--vm->handler_count];
        while (vm->frame_count > handler.frame_count) hvm_pop_frame(vm);
        vm->stack_top = handler.stack_top;
        if (vm->has_thrown) {
            caught = vm->thrown;
        } else {
            HStringObject* text = hvm_string_new(vm, vm->last_error, (uint32_t)strlen(vm->last_error));
            if (!text) return code;
            caught = hvm_value_object((HObject*)text);
        }
        vm->has_thrown = false;
        if (vm->stack_top >= vm->stack + HVM_STACK_MAX) return code;
        *vm->stack_top++ = caught;
        vm->frames[vm->frame_count - 1].ip = handler.ip;
    }
}
