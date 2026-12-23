# Function List

Generated from the source tree on 2026-12-23.

## HOSC functions

### HVM virtual machine (`hosc run`)

| Function | Purpose |
|---|---|
| `print(x)` | Print one value |
| `len(x)` | Items in an array, or characters in a string |
| `push(a, x)` | Append to an array |
| `pop(a)` | Remove and return the last item |
| `has` `keys` `remove` | Maps |
| `yield` `sleep` `wait_all` | Tasks |
| `http.get` `http.post` | Network (needs libcurl) |
| `json.parse` `json.stringify` | JSON |
| `str` `int` `float` | Convert values |
| `substr` `find` `split` `join` `replace` `upper` `lower` `trim` | Strings |
| `abs` `min` `max` `floor` `ceil` `round` `sqrt` `pow` `random` `random_int` | Math |
| `input` `read_file` `write_file` `file_exists` | Input and files |
| `audio.play(path)` | Play audio and wait until done |

### GUI apps (`hosc_framework`, `gui.*`)

`gui.open`, `gui.running`, `gui.clear`, `gui.rect`, `gui.label`, `gui.button`, `gui.image`, `gui.show`, `gui.close`, `gui.mouse_x`, `gui.mouse_y`, `gui.mouse_down`, `gui.key`, `gui.width`, `gui.height`

### Older command scripts

Read from `framework/src/hosc_framework.c`; the commands were not run individually.

`window`, `theme`, `panel`, `label`, `text`, `button`, `seekbar`, `image`, `rect`, `print`, `audio.play`, `audio.stop`, `play_sound`, `media_player`, `win32_message_box`, `system.messageBox`, `on_click`, `on_key`, `on_mouse_move`, `pump_events`, `loop`

## Source code functions

Function definitions in `.c`, `.cpp` and `.ts` files, excluding build, bin and third-party folders. Total: 1076 (a name found in several files counts once per file).

| Module | Functions |
|---|---|
| `bootstrap` | 183 |
| `cli` | 19 |
| `compiler` | 196 |
| `core` | 3 |
| `framework` | 324 |
| `legacy` | 42 |
| `runtime` | 10 |
| `services` | 137 |
| `tests` | 12 |
| `tools` | 45 |
| `vm` | 64 |
| `vscode-extension` | 41 |

## bootstrap

### `bootstrap/src/bootstrap.c`

- `bs_run_file`
- `bs_run_source_bytecode`
- `bs_run_source_interpreter`
- `read_file`

### `bootstrap/src/bs_ast.c`

- `alloc_node`
- `bs_ast_clone`
- `bs_ast_free`
- `bs_ast_list_append`
- `bs_ast_list_free`
- `bs_ast_list_init`
- `bs_ast_new_assign`
- `bs_ast_new_binary`
- `bs_ast_new_block`
- `bs_ast_new_break`
- `bs_ast_new_call`
- `bs_ast_new_command_def`
- `bs_ast_new_continue`
- `bs_ast_new_custom_call`
- `bs_ast_new_expr_stmt`
- `bs_ast_new_for`
- `bs_ast_new_func_decl`
- `bs_ast_new_identifier`
- `bs_ast_new_if`
- `bs_ast_new_import`
- `bs_ast_new_literal`
- `bs_ast_new_macro_def`
- `bs_ast_new_package`
- `bs_ast_new_print`
- `bs_ast_new_return`
- `bs_ast_new_unary`
- `bs_ast_new_var_decl`
- `bs_ast_new_while`
- `bs_ast_print`

### `bootstrap/src/bs_ast_rewriter.c`

- `bs_ast_expand_macro`
- `bs_ast_rewrite`
- `bs_ast_rewriter_init`
- `substitute_ast_params`

### `bootstrap/src/bs_bytecode.c`

- `bs_chunk_add_constant`
- `bs_chunk_disassemble`
- `bs_chunk_free`
- `bs_chunk_init`
- `bs_chunk_write`
- `byte_instruction`
- `constant_instruction`
- `disassemble_instruction`
- `jump_instruction`
- `simple_instruction`

### `bootstrap/src/bs_codegen.c`

- `add_constant`
- `add_local`
- `begin_scope`
- `bs_compile_ast`
- `bs_compiler_init`
- `compile_expr`
- `compile_stmt`
- `emit_byte`
- `emit_jump`
- `emit_loop`
- `emit_two`
- `end_scope`
- `patch_jump`
- `resolve_local`

### `bootstrap/src/bs_command_registry.c`

- `bs_command_registry_free`
- `bs_command_registry_has`
- `bs_command_registry_init`
- `bs_command_registry_lookup`
- `bs_register_ast_command`
- `bs_register_macro`
- `bs_register_native_command`
- `free_command`
- `registry_add_internal`

### `bootstrap/src/bs_interpreter.c`

- `bs_eval_expression`
- `bs_eval_program`
- `bs_eval_statement`
- `result_error`
- `result_ok`
- `result_return`
- `string_concat`

### `bootstrap/src/bs_lexer.c`

- `advance`
- `bs_lexer_init`
- `bs_lexer_next_token`
- `bs_lexer_peek_token`
- `bs_token_type_name`
- `check_keyword`
- `identifier`
- `is_at_end`
- `make_error_token`
- `make_token`
- `match`
- `number_literal`
- `peek`
- `peek_next`
- `raw_backtick_string`
- `skip_whitespace_and_comments`
- `string_literal`

### `bootstrap/src/bs_parser.c`

- `additive`
- `advance`
- `assignment`
- `block_statement`
- `bs_parser_init`
- `bs_parser_parse_expression`
- `bs_parser_parse_program`
- `bs_parser_parse_statement`
- `call_or_member`
- `check`
- `comparison`
- `consume`
- `equality`
- `expression`
- `extension_declaration`
- `for_statement`
- `func_declaration`
- `if_statement`
- `logical_and`
- `logical_or`
- `match`
- `multiplicative`
- `primary`
- `print_statement`
- `statement`
- `unary`
- `var_declaration`
- `while_statement`

### `bootstrap/src/bs_repl.c`

- `bs_repl_start`

### `bootstrap/src/bs_runtime.c`

- `bootstrap_register_command`
- `bs_env_assign`
- `bs_env_create`
- `bs_env_define`
- `bs_env_free`
- `bs_env_get`
- `bs_runtime_create`
- `bs_runtime_free`
- `bs_runtime_pop_scope`
- `bs_runtime_push_scope`
- `bs_runtime_register_builtins`
- `builtin_assert_eq`
- `builtin_callwindow`
- `builtin_clock`
- `builtin_log`

### `bootstrap/src/bs_value.c`

- `bs_bool`
- `bs_clone_value`
- `bs_float`
- `bs_free_value`
- `bs_function`
- `bs_int`
- `bs_is_truthy`
- `bs_native_ptr`
- `bs_null`
- `bs_print_value`
- `bs_string`
- `bs_string_take`
- `bs_type_name`
- `bs_values_equal`

### `bootstrap/src/bs_vm.c`

- `bs_vm_free`
- `bs_vm_init`
- `bs_vm_peek`
- `bs_vm_pop`
- `bs_vm_push`
- `bs_vm_run`
- `is_string_or_number`
- `runtime_error`

### `bootstrap/src/commands/draw_rect.c`

- `bs_native_draw_rect`
- `draw_rect_register`

### `bootstrap/src/commands/make_window.c`

- `bs_native_make_window`
- `make_window_register`

### `bootstrap/src/commands/play_sound.c`

- `bs_native_play_sound`
- `play_sound_register`

### `bootstrap/src/commands/send_packet.c`

- `bs_native_send_packet`
- `send_packet_register`

### `bootstrap/src/main.c`

- `main`
- `native_make_window`
- `print_usage`

### `bootstrap/tests/test_bootstrap.c`

- `capi_double_cmd`
- `dummy_native`
- `main`
- `make_rt`
- `print_summary`
- `run`
- `section`
- `test_c_api`
- `test_command_registry`
- `test_interpreter`
- `test_lexer`
- `test_parser`

## cli

### `cli/hosc/src/cli_options.c`

- `hosc_cli_replace_extension`

### `cli/hosc/src/cli_output.c`

- `hosc_cli_print_diagnostics`
- `hosc_cli_print_usage`

### `cli/hosc/src/command_build.c`

- `hosc_cli_command_build`
- `hosc_cli_command_build_ex`

### `cli/hosc/src/command_check.c`

- `hosc_cli_command_check`

### `cli/hosc/src/command_fmt.c`

- `format_text`
- `hosc_cli_command_fmt`
- `hosc_cli_command_fmt_ex`
- `read_text`

### `cli/hosc/src/command_run.c`

- `hosc_cli_command_run`
- `hosc_cli_command_run_ex`

### `cli/hosc/src/command_test.c`

- `hosc_cli_command_test`

### `cli/hosc/src/command_version.c`

- `hosc_cli_command_version`

### `cli/hosc/src/main.c`

- `configure_console_encoding`
- `main`
- `parse_build`
- `parse_fmt`
- `parse_run`

## compiler

### `compiler/src/arena.c`

- `arena_alloc`
- `arena_create`
- `arena_destroy`
- `arena_reset`
- `arena_strdup`

### `compiler/src/arena.cpp`

- `arena_alloc`
- `arena_create`
- `arena_destroy`
- `arena_reset`
- `arena_strdup`

### `compiler/src/ast_utils.c`

- `ast_get_arena`
- `ast_list_append`
- `ast_release_arena`
- `ast_set_arena`
- `create_ast_node`
- `free_ast`
- `free_list`

### `compiler/src/codegen.c`

- `buf_appendf`
- `buf_ensure`
- `buf_init`
- `build_indent`
- `clear_var_types`
- `codegen_generate`
- `emit_function_signature`
- `escape_c_string`
- `expr_c_type`
- `finalize_codegen`
- `gen_block`
- `gen_expr`
- `gen_for_clause`
- `gen_function`
- `gen_program`
- `gen_statement`
- `generate_code`
- `init_codegen`
- `lookup_var_type`
- `op_to_str`
- `print_fmt_for_expr`
- `remember_var_type`

### `compiler/src/core.c`

- `main`
- `print_usage`
- `read_file`

### `compiler/src/diag/diagnostic.c`

- `hosc_diag_bag_add`
- `hosc_diag_bag_free`
- `hosc_diag_bag_init`
- `hosc_diag_bag_print`
- `hosc_diag_has_errors`
- `hosc_diag_strdup`
- `print_source_snippet`

### `compiler/src/frontend/pipeline.c`

- `add_constant_float`
- `add_constant_int`
- `add_constant_string`
- `add_global`
- `add_local`
- `add_string`
- `collect_functions`
- `compile_block`
- `compile_call`
- `compile_expression`
- `compile_logical`
- `compile_statement`
- `dirname_of`
- `emit_indexed`
- `emit_jump`
- `emit_op`
- `emit_u16`
- `emit_u8`
- `find_local`
- `function_index_by_name`
- `hosc_build_ast_bytecode`
- `hosc_compile_file`
- `hosc_compile_memory`
- `hosc_compile_result_free`
- `hosc_dup_cstr`
- `hosc_dup_range_len`
- `hosc_looks_like_framework_script`
- `hosc_read_file`
- `hosc_write_bytecode_file`
- `is_absolute_path`
- `is_path_separator`
- `join_path`
- `module_to_path`
- `parse_import_line`
- `patch_jump`
- `path_list_contains`
- `path_list_free`
- `path_list_pop`
- `path_list_push`
- `resolve_imports_for_file`
- `resolve_imports_recursive`
- `sb_append`
- `sb_append_n`
- `sb_free`
- `sb_steal`
- `skip_spaces`
- `starts_with_word`
- `warn_dead_top_level`

### `compiler/src/lexer.c`

- `dup_range`
- `free_partial_tokens`
- `free_tokens`
- `is_ident_part`
- `is_ident_start`
- `lexer_get_last_error`
- `lexer_get_last_error_span`
- `lexer_set_error`
- `lexer_tokenize`
- `make_simple`

### `compiler/src/parser.c`

- `adjacent_pair`
- `advance_tok`
- `append_text`
- `check`
- `check_depth_enter`
- `check_depth_leave`
- `compound_ahead`
- `consume_statement_end`
- `count_tokens`
- `create_ast_node_at`
- `current_token`
- `dup_str`
- `dup_str_n`
- `find_closest_function_or_keyword`
- `find_closest_keyword`
- `free_node_list`
- `is_assignment_start`
- `is_at_end`
- `is_simple`
- `make_decl`
- `make_name`
- `make_node`
- `make_string_expr`
- `match`
- `min_edit_distance`
- `next_is_index`
- `parse_array_literal`
- `parse_assignment_core`
- `parse_audio_play_config_args`
- `parse_block`
- `parse_break_or_continue`
- `parse_comparison`
- `parse_compound`
- `parse_equality`
- `parse_expr_statement_core`
- `parse_expression`
- `parse_factor`
- `parse_for`
- `parse_for_in`
- `parse_function`
- `parse_identifier_path`
- `parse_if`
- `parse_import`
- `parse_logic_and`
- `parse_logic_or`
- `parse_package`
- `parse_postfix`
- `parse_primary`
- `parse_print`
- `parse_prints`
- `parse_return`
- `parse_statement`
- `parse_statement_internal`
- `parse_switch`
- `parse_term`
- `parse_text`
- `parse_unary`
- `parse_var_decl_core`
- `parse_while`
- `parse_window`
- `parser_create`
- `parser_free`
- `parser_get_error`
- `parser_get_last_error`
- `parser_get_last_error_span`
- `parser_parse`
- `parser_parse_expression`
- `parser_parse_from_tokens`
- `parser_parse_program`
- `parser_parse_statement`
- `parser_set_error`
- `peek_type`
- `step_ahead`
- `token_starts_statement`

### `compiler/src/sema/symbol_table.c`

- `hosc_strdup`
- `hosc_symbol_table_create`
- `hosc_symbol_table_define`
- `hosc_symbol_table_find_closest`
- `hosc_symbol_table_free`
- `hosc_symbol_table_lookup`
- `hosc_symbol_table_lookup_current`
- `hosc_type_to_string`
- `min_edit_distance`

### `compiler/src/sema/type_checker.c`

- `check_expression`
- `check_statement`
- `hosc_type_check`
- `node_span`
- `register_builtins`
- `token_op_to_string`

## core

### `core/src/file_utils.c`

- `hosc_read_file_bytes`
- `hosc_read_text_file`
- `read_file_internal`

## framework

### `framework/legacy/hosc_gui.c`

- `hosc_gui_backend`
- `hosc_gui_backend_name`
- `hosc_gui_clear_event_queue`
- `hosc_gui_create_window`
- `hosc_gui_draw_text`
- `hosc_gui_event_queue_is_full`
- `hosc_gui_init`
- `hosc_gui_is_running`
- `hosc_gui_message_box`
- `hosc_gui_poll_event`
- `hosc_gui_pop_event`
- `hosc_gui_pump_events`
- `hosc_gui_push_event`
- `hosc_gui_shutdown`
- `hosc_gui_state`
- `hosc_gui_wndproc`

### `framework/legacy/hosc_modules.c`

- `core_module_cleanup`
- `core_module_get_function`
- `core_module_init`
- `core_module_is_loaded`
- `gui_module_cleanup`
- `gui_module_get_function`
- `gui_module_init`
- `gui_module_is_loaded`
- `io_module_cleanup`
- `io_module_get_function`
- `io_module_init`
- `io_module_is_loaded`
- `math_module_cleanup`
- `math_module_get_function`
- `math_module_init`
- `math_module_is_loaded`
- `string_module_cleanup`
- `string_module_get_function`
- `string_module_init`
- `string_module_is_loaded`
- `win32_module_cleanup`
- `win32_module_get_function`
- `win32_module_init`
- `win32_module_is_loaded`

### `framework/legacy/hosc_runtime.c`

- `api_get_function`
- `api_list_functions`
- `api_register_function`
- `api_unregister_function`
- `error_clear`
- `error_get_last`
- `error_report`
- `error_set_handler`
- `hosc_allocate`
- `hosc_api_state`
- `hosc_array_create`
- `hosc_array_destroy`
- `hosc_call_function`
- `hosc_deallocate`
- `hosc_dictionary_create`
- `hosc_dictionary_destroy`
- `hosc_error_state`
- `hosc_load_module`
- `hosc_log`
- `hosc_logger_state`
- `hosc_memory_state`
- `hosc_module_state`
- `hosc_now_ms`
- `hosc_reallocate`
- `hosc_report_error`
- `hosc_runtime_get_api_registry`
- `hosc_runtime_get_error_handler`
- `hosc_runtime_get_logger`
- `hosc_runtime_get_memory_manager`
- `hosc_runtime_get_module_registry`
- `hosc_runtime_get_state`
- `hosc_runtime_init`
- `hosc_runtime_shutdown`
- `hosc_strdup_local`
- `hosc_string_create`
- `hosc_string_destroy`
- `hosc_unload_module`
- `log_level_to_string`
- `logger_flush`
- `logger_log`
- `logger_set_level`
- `logger_set_output`
- `memory_allocate`
- `memory_deallocate`
- `memory_dump_stats`
- `memory_get_allocated_size`
- `memory_header_size`
- `memory_reallocate`
- `memory_track_alloc`
- `memory_track_free`
- `module_get`
- `module_list_all`
- `module_load`
- `module_registry_add`
- `module_unload`

### `framework/src/hosc_app.c`

- `as_string`
- `color`
- `gui_button`
- `gui_clear`
- `gui_close`
- `gui_image`
- `gui_key`
- `gui_label`
- `gui_mouse_down`
- `gui_mouse_x`
- `gui_mouse_y`
- `gui_open`
- `gui_rect`
- `gui_running`
- `gui_show`
- `hosc_app_run`
- `ints`

### `framework/src/hosc_framework.c`

- `add_instruction`
- `build_output_path`
- `capture_current_directory`
- `collect_frame_events`
- `copy_cstr`
- `copy_file_stream`
- `draw_button`
- `draw_label`
- `draw_media_player`
- `draw_panel`
- `draw_seekbar`
- `execute_program`
- `file_name_only`
- `format_time_ms`
- `handle_button_clicks`
- `handle_click_events`
- `handle_key_events`
- `handle_media_player_clicks`
- `handle_mouse_move_events`
- `handle_seekbar_clicks`
- `is_app_script`
- `load_embedded_program`
- `load_hbc_file`
- `main`
- `opcode_name`
- `parse_audio_play_statement`
- `parse_audio_stop_statement`
- `parse_bool`
- `parse_button_statement`
- `parse_char`
- `parse_identifier`
- `parse_image_statement`
- `parse_int`
- `parse_label_statement`
- `parse_loop_begin`
- `parse_loop_block_end`
- `parse_loop_end`
- `parse_loop_statement`
- `parse_media_player_statement`
- `parse_message_box_statement`
- `parse_on_click_statement`
- `parse_on_key_statement`
- `parse_on_mouse_move_statement`
- `parse_panel_statement`
- `parse_play_sound_statement`
- `parse_print_statement`
- `parse_pump_statement`
- `parse_quoted_string`
- `parse_rect_statement`
- `parse_script_file`
- `parse_seekbar_statement`
- `parse_statement_end`
- `parse_system_message_box_statement`
- `parse_text_statement`
- `parse_theme_statement`
- `parse_tone_string`
- `parse_window_statement`
- `print_usage`
- `read_window_statement`
- `reset_ui_theme`
- `skip_spaces`
- `sleep_ms`
- `starts_with`
- `theme_color`
- `window_statement_complete`
- `write_build_artifact`
- `write_hbc_file`
- `write_standalone_exe`

### `framework/src/hosc_modules.c`

- `core_module_cleanup`
- `core_module_get_function`
- `core_module_init`
- `core_module_is_loaded`
- `gui_module_cleanup`
- `gui_module_get_function`
- `gui_module_init`
- `gui_module_is_loaded`
- `io_module_cleanup`
- `io_module_get_function`
- `io_module_init`
- `io_module_is_loaded`
- `math_module_cleanup`
- `math_module_get_function`
- `math_module_init`
- `math_module_is_loaded`
- `string_module_cleanup`
- `string_module_get_function`
- `string_module_init`
- `string_module_is_loaded`
- `win32_module_cleanup`
- `win32_module_get_function`
- `win32_module_init`
- `win32_module_is_loaded`

### `framework/src/hosc_runtime.c`

- `api_get_function`
- `api_list_functions`
- `api_register_function`
- `api_unregister_function`
- `error_clear`
- `error_get_last`
- `error_report`
- `error_set_handler`
- `hosc_allocate`
- `hosc_apply_window_icon`
- `hosc_array_create`
- `hosc_array_destroy`
- `hosc_audio_build_argv`
- `hosc_audio_detect_player`
- `hosc_audio_find_in_path`
- `hosc_audio_get_duration_ms`
- `hosc_audio_get_position_ms`
- `hosc_audio_has_internal_playback`
- `hosc_audio_play_file`
- `hosc_audio_probe_duration_ms`
- `hosc_audio_reap_if_finished`
- `hosc_audio_seek_ms`
- `hosc_audio_spawn`
- `hosc_audio_stop`
- `hosc_audio_stop_internal`
- `hosc_call_function`
- `hosc_deallocate`
- `hosc_destroy_window_icon`
- `hosc_dictionary_create`
- `hosc_dictionary_destroy`
- `hosc_ensure_backbuffer`
- `hosc_gdiplus_init`
- `hosc_gdiplus_shutdown`
- `hosc_gui_backend`
- `hosc_gui_backend_name`
- `hosc_gui_begin_draw`
- `hosc_gui_clear_event_queue`
- `hosc_gui_create_window`
- `hosc_gui_create_window_ex`
- `hosc_gui_draw_image`
- `hosc_gui_draw_rect`
- `hosc_gui_draw_round_rect`
- `hosc_gui_draw_text`
- `hosc_gui_draw_text_styled`
- `hosc_gui_event_callback`
- `hosc_gui_event_queue_is_full`
- `hosc_gui_flush`
- `hosc_gui_init`
- `hosc_gui_is_running`
- `hosc_gui_pick_audio_file`
- `hosc_gui_poll_event`
- `hosc_gui_pop_event`
- `hosc_gui_present`
- `hosc_gui_pump_events`
- `hosc_gui_push_event`
- `hosc_gui_resume_present`
- `hosc_gui_shutdown`
- `hosc_gui_suspend_present`
- `hosc_gui_update_backend_enum`
- `hosc_is_absolute_path`
- `hosc_load_module`
- `hosc_log`
- `hosc_lparam_x`
- `hosc_lparam_y`
- `hosc_media_callback_add_ref`
- `hosc_media_callback_on_event`
- `hosc_media_callback_query_interface`
- `hosc_media_callback_release`
- `hosc_media_foundation_init`
- `hosc_media_foundation_shutdown`
- `hosc_mpv_drain_log`
- `hosc_mpv_ensure`
- `hosc_mpv_shutdown`
- `hosc_normalize_windows_path`
- `hosc_now_ms`
- `hosc_path_is_absolute`
- `hosc_reallocate`
- `hosc_register_window_class`
- `hosc_release_backbuffer`
- `hosc_report_error`
- `hosc_runtime_get_api_registry`
- `hosc_runtime_get_error_handler`
- `hosc_runtime_get_logger`
- `hosc_runtime_get_memory_manager`
- `hosc_runtime_get_module_registry`
- `hosc_runtime_get_state`
- `hosc_runtime_init`
- `hosc_runtime_resolve_path`
- `hosc_runtime_set_base_dir`
- `hosc_runtime_shutdown`
- `hosc_strdup_local`
- `hosc_string_create`
- `hosc_string_destroy`
- `hosc_unload_module`
- `hosc_utf8_to_wide`
- `hosc_vlc_ensure`
- `hosc_vlc_shutdown`
- `hosc_wide_to_utf8`
- `hosc_window_proc`
- `log_level_to_string`
- `logger_flush`
- `logger_log`
- `logger_set_level`
- `logger_set_output`
- `memory_allocate`
- `memory_deallocate`
- `memory_dump_stats`
- `memory_get_allocated_size`
- `memory_header_size`
- `memory_reallocate`
- `memory_track_alloc`
- `memory_track_free`
- `module_get`
- `module_list_all`
- `module_load`
- `module_registry_add`
- `module_unload`
- `win32_backend_available`
- `win32_backend_init`
- `win32_backend_shutdown`

## legacy

### `legacy/standalone-compiler/hosc_compiler.c`

- `compile_to_bytecode`
- `dup_cstr`
- `dup_range`
- `file_exists`
- `free_partially_read_instructions`
- `get_dirname`
- `has_extension`
- `hosc_compile_cli`
- `import_directive_free`
- `is_ident_char`
- `is_ident_start_char`
- `is_safe_path`
- `module_to_path`
- `normalize_path`
- `parse_alias_suffix`
- `parse_ident_path_token`
- `parse_import_directive`
- `path_is_absolute`
- `path_join`
- `print_usage`
- `read_bytecode`
- `read_file`
- `resolve_import_path`
- `resolve_imports_recursive`
- `resolve_source_with_imports`
- `rewrite_prefixed_calls`
- `run_c_compiler`
- `sb_append`
- `sb_append_n`
- `sb_free`
- `sb_init`
- `sb_reserve`
- `sb_steal`
- `skip_spaces`
- `starts_with_kw`
- `strlist_contains`
- `strlist_free`
- `strlist_pop`
- `strlist_push`
- `strlist_push_unique`
- `write_bytecode`
- `write_c_file`

## runtime

### `runtime/src/bundle/exe_stub.c`

- `hosc_bundle_stub_main`

### `runtime/src/embed/embed_api.c`

- `hosc_runtime_create`
- `hosc_runtime_destroy`
- `hosc_runtime_execute`
- `hosc_runtime_register_native`
- `hosc_runtime_run_bytecode`
- `hosc_runtime_run_file`

### `runtime/src/entry/bundle_loader.c`

- `hosc_runtime_load_hbc_file`

### `runtime/src/entry/main_host.c`

- `main`

### `runtime/src/platform/platform_win32.c`

- `hosc_platform_name`

## services

### `services/src/runtime_gui.c`

- `gui_apply_click_focus_from_commands`
- `gui_buffer_append_char`
- `gui_buffer_set`
- `gui_clear_commands`
- `gui_create_window`
- `gui_debug_enabled`
- `gui_file_dialog`
- `gui_find_widget_state`
- `gui_free_commands`
- `gui_free_inputs`
- `gui_free_textareas`
- `gui_free_widgets`
- `gui_get_input_state`
- `gui_get_textarea_state`
- `gui_get_widget_state`
- `gui_handle_vscroll`
- `gui_headless_mode`
- `gui_layout_place_widget`
- `gui_menu_setup_notepad`
- `gui_now_ms`
- `gui_op_clear`
- `gui_op_create_window`
- `gui_op_delta_time`
- `gui_op_draw_button`
- `gui_op_draw_button_state`
- `gui_op_draw_image`
- `gui_op_draw_input`
- `gui_op_draw_input_state`
- `gui_op_draw_text`
- `gui_op_draw_textarea`
- `gui_op_file_open_dialog`
- `gui_op_file_save_dialog`
- `gui_op_get_mouse_x`
- `gui_op_get_mouse_y`
- `gui_op_input_set`
- `gui_op_is_key_down`
- `gui_op_is_mouse_down`
- `gui_op_is_mouse_hover`
- `gui_op_layout_column`
- `gui_op_layout_grid`
- `gui_op_layout_next`
- `gui_op_layout_reset`
- `gui_op_layout_row`
- `gui_op_loop`
- `gui_op_menu_event`
- `gui_op_menu_setup_notepad`
- `gui_op_scroll_set_range`
- `gui_op_scroll_y`
- `gui_op_set_bg_color`
- `gui_op_set_color`
- `gui_op_set_font_size`
- `gui_op_textarea_set`
- `gui_op_was_key_press`
- `gui_op_was_mouse_click`
- `gui_op_was_mouse_up`
- `gui_open_file_dialog`
- `gui_point_in_rect`
- `gui_pump_events`
- `gui_push_cmd`
- `gui_register_class`
- `gui_register_widget_rect`
- `gui_request_repaint`
- `gui_reset_style_defaults`
- `gui_reset_transient_input`
- `gui_run_loop_until_close`
- `gui_save_file_dialog`
- `gui_scroll_to`
- `gui_shutdown`
- `gui_take_menu_event`
- `gui_take_mouse_click_in_rect`
- `gui_take_mouse_focus_in_rect`
- `gui_update_scrollbar`
- `hvm_gui_create`
- `hvm_gui_destroy`
- `hvm_gui_handle_opcode`
- `hvm_gui_post_run`
- `hvm_gui_reset_for_run`
- `hvm_gui_wndproc`

### `services/src/runtime_gui_backend.c`

- `hvm_gui_backend_get`
- `hvm_gui_backend_register`
- `hvm_gui_backend_select`

### `services/src/runtime_gui_backend_console.c`

- `console_available`
- `console_create_window`
- `console_destroy_window`
- `console_draw_rect`
- `console_draw_rect_outline`
- `console_draw_round_rect`
- `console_draw_text`
- `console_get_height`
- `console_get_scroll_y`
- `console_get_width`
- `console_init`
- `console_is_running`
- `console_now_ms`
- `console_pump_events`
- `console_request_repaint`
- `console_set_scroll_range`
- `console_shutdown`
- `console_sleep_ms`

### `services/src/runtime_gui_backend_x11.c`

- `hvm_gui_x11_begin_frame`
- `hvm_gui_x11_end_frame`
- `x11_available`
- `x11_create_window`
- `x11_destroy_window`
- `x11_draw_image`
- `x11_draw_rect`
- `x11_draw_rect_outline`
- `x11_draw_round_rect`
- `x11_draw_text`
- `x11_get_height`
- `x11_get_scroll_y`
- `x11_get_width`
- `x11_host_is_lsb_first`
- `x11_init`
- `x11_is_running`
- `x11_keycode_to_keysym`
- `x11_mask_shift`
- `x11_now_ms`
- `x11_pop_event`
- `x11_pump_events`
- `x11_push_event`
- `x11_request_repaint`
- `x11_rgb`
- `x11_set_scroll_range`
- `x11_shutdown`
- `x11_sleep_ms`

### `services/src/runtime_services.c`

- `default_call_native`
- `default_post_run`
- `default_reset_for_run`
- `default_sleep_ms`
- `find_gui_opcode`
- `hvm_runtime_services_call_native`
- `hvm_runtime_services_create_default`
- `hvm_runtime_services_destroy`
- `hvm_runtime_services_post_run`
- `hvm_runtime_services_reset_for_run`
- `hvm_runtime_services_sleep_ms`

## tests

### `tests/security_regression.c`

- `expect_true`
- `main`
- `make_base_bytecode`
- `test_browser_native_is_part_of_hosc_language`
- `test_compiler_memory_length_and_lexer_diagnostic`
- `test_gc_preserves_roots_and_reclaims_garbage`
- `test_import_resolution_and_duplicate_imports`
- `test_invalid_function_code_range`
- `test_loader_rejects_truncated_string`
- `test_parser_depth_limit`
- `test_stack_overflow_is_reported`
- `test_valid_nil_return`

## tools

### `tools/hosc_cli.c`

- `ends_with_ci`
- `ensure_capacity`
- `format_source_text`
- `main`
- `make_temp_path`
- `print_modern_usage`
- `print_version`
- `read_text_file`
- `replace_extension`
- `run_build_command`
- `run_check_command`
- `run_fmt_command`
- `run_legacy`
- `run_run_command`
- `streq`
- `write_text_file`

### `tools/legacy/codegen_backup.c`

- `codegen_generate`
- `codegen_generate_expression`
- `codegen_generate_program`
- `codegen_generate_statement`

### `tools/legacy/codegen_simple.c`

- `codegen_generate`

### `tools/legacy/hosc_engine.c`

- `hosc_engine_compile`
- `hosc_engine_execute`

### `tools/legacy/hosc_example.c`

- `main`

### `tools/legacy/hosc_lib.c`

- `hosc_cleanup`
- `hosc_compile`
- `hosc_execute`
- `hosc_init`
- `hosc_quick_compile`
- `hosc_quick_execute`

### `tools/legacy/hvm_example.c`

- `main`

### `tools/tests/test_compiler.c`

- `block_stmt`
- `find_function`
- `first_decl`
- `free_program`
- `has_opcode`
- `main`
- `test_codegen_function_program`
- `test_codegen_statement`
- `test_hvm_gui_pipeline`
- `test_lexer`
- `test_parser_binary`
- `test_parser_gui`
- `test_parser_let`
- `test_parser_print`

## vm

### `vm/src/bytecode/loader.c`

- `hvm_bytecode_load_file`
- `hvm_checked_section_size`
- `hvm_file_has_remaining`
- `hvm_loader_error`
- `hvm_read_section`
- `hvm_validate_loaded_bytecode`

### `vm/src/core/call_frame.c`

- `hvm_pop_frame`
- `hvm_push_frame`

### `vm/src/core/dispatch.c`

- `hvm_read_u16`

### `vm/src/core/interpreter_loop.c`

- `hvm_arithmetic`
- `hvm_as_double`
- `hvm_call_value`
- `hvm_concat_values`
- `hvm_find_function_index`
- `hvm_interpret_loop`
- `hvm_is_number`
- `hvm_peek`
- `hvm_pop`
- `hvm_push`
- `hvm_read_operand_u16`
- `hvm_stack_count`

### `vm/src/core/vm.c`

- `hvm_create`
- `hvm_destroy`
- `hvm_execute`
- `hvm_execute_entry`
- `hvm_last_error`
- `hvm_load_bytecode`
- `hvm_opcode_has_u16_operand`
- `hvm_set_error`
- `hvm_validate_bytecode_module`
- `hvm_validate_function_code`

### `vm/src/memory/gc_mark_sweep.c`

- `hvm_collect_garbage`
- `hvm_free_all_objects`
- `hvm_mark_object`
- `hvm_mark_roots`
- `hvm_mark_value`
- `hvm_sweep`

### `vm/src/native/native_registry.c`

- `hvm_as_array`
- `hvm_audio_try_player`
- `hvm_lookup_native`
- `hvm_native_audio_play`
- `hvm_native_len`
- `hvm_native_pop`
- `hvm_native_print`
- `hvm_native_push`
- `hvm_register_builtin_natives`
- `hvm_register_native`

### `vm/src/object/object.c`

- `hvm_allocate_object`
- `hvm_array_new`
- `hvm_array_push`
- `hvm_free_object`

### `vm/src/object/string.c`

- `hvm_hash_string`
- `hvm_native_new`
- `hvm_strdup_len`
- `hvm_string_new`

### `vm/src/object/value.c`

- `hvm_print_array`
- `hvm_value_bool`
- `hvm_value_equals`
- `hvm_value_float`
- `hvm_value_int`
- `hvm_value_is_truthy`
- `hvm_value_nil`
- `hvm_value_object`
- `hvm_value_print`

## vscode-extension

### `vscode-extension/src/debugAdapter.ts`

- `colorize`
- `constructor`
- `continueRequest`
- `disconnectRequest`
- `evaluateRequest`
- `initializeRequest`
- `launchRequest`
- `nextRequest`
- `pauseRequest`
- `runProgram`
- `scopesRequest`
- `setBreakPointsRequest`
- `spawnRunner`
- `stackTraceRequest`
- `stepInRequest`
- `stepOutRequest`
- `terminateDebugSession`
- `threadsRequest`
- `variablesRequest`

### `vscode-extension/src/extension.ts`

- `activate`
- `deactivate`
- `provideDebugConfigurations`
- `resolveDebugConfiguration`

### `vscode-extension/src/findTool.ts`

- `findTool`

### `vscode-extension/src/hoscCompiler.ts`

- `parseHoscDiagnosticsOutput`
- `resolveHoscExecutable`
- `runHoscCheck`
- `toVsCodeDiagnostics`

### `vscode-extension/src/languageFeatures.ts`

- `check`
- `escapeRegExp`
- `expandToBlockEnd`
- `indexFuncDeclarations`
- `provideCompletionItems`
- `provideDefinition`
- `provideDocumentFormattingEdits`
- `provideDocumentSemanticTokens`
- `provideDocumentSymbols`
- `provideHover`
- `registerDiagnostics`
- `registerLanguageFeatures`
- `scheduleCheck`
