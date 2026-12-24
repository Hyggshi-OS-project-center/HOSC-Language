# Compiler Architecture

The bootstrap compiler exposes the final public API shape now:

- `hosc_compile_file`
- `hosc_compile_memory`
- `hosc_write_bytecode_file`
- `hosc_compile_result_free`

`compiler/src/parser.c` and `compiler/src/frontend/pipeline.c` provide the active parser and compiler pipeline. The files under `parser/`, `ir/`, `codegen/`, `module/`, and `frontend/compile_session.c` are transitional placeholders and are not yet wired as the structured frontend architecture.
