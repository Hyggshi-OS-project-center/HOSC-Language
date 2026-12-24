# HOSC Implementation Status

This is a source-based status map. “Implemented” means there is active source
and a usable path in this checkout; it does not imply production hardening.

## Implemented

- Main C compiler path in `compiler/src/parser.c` and
  `compiler/src/frontend/pipeline.c`, with lexer, AST, diagnostics, CLI, and
  bytecode output.
- HVM execution, call frames, native registry, task support, and mark-sweep GC
  implementation.
- CLI `run`, `build`, `check`, `fmt`, `test`, and `version` commands.
- Import expansion in the active compiler pipeline.
- Separate framework runtime and VS Code extension source.
- Standalone Node LSP with compiler-backed diagnostics, completion, hover,
  definition, references, document symbols, and formatting.
- Twelve CTest cases, including a Stage 0/Compiler 1 shared corpus, HBC1
  build/load/run round trip, byte I/O permission checks, and language regressions.
- Initial Compiler 1 prototype in HOSC for print statements,
  arithmetic/comparison expressions, integer arrays, string-keyed maps with
  integer values, limited literal-boolean `if/else` and `while` forms, and
  string-parameter helper declaration/call parsing with arity checks.
- Portable HBC1 writer with explicit little-endian fields; loader retains HBC0
  compatibility.
- HVM bytecode validation for instruction operands and branch target bounds.
- Configurable per-run instruction and managed-heap budgets, with 10,000,000
  instructions and 64 MiB as defaults.
- Explicit host opt-in for HTTP natives; filesystem natives also remain
  opt-in.

## Experimental or limited

- Semantic analysis and type checking exist, but the accepted language and
  guarantees remain narrower than a complete statically typed language.
- Tasks and HTTP/JSON natives exist; scheduling, cancellation behavior,
  failure handling, and cross-platform coverage need broader validation.
- Framework GUI/event execution is a separate runtime path from the main
  compiler and VM.
- The bootstrap compiler is not the same implementation as the active CMake
  compiler path; keep their supported features explicit.
- The VS Code extension provides direct editor integrations. The standalone
  LSP server has not yet been exercised inside a real editor client and uses
  text-based symbol indexing for navigation.

## Not present in this checkout

- Optional CEF browser implementation. CMake only adds `browser/` when a CEF
  distribution is configured, but the source directory is absent.
- Structured frontend architecture in `compiler/src/parser/parser.c`,
  `compiler/src/codegen/bytecode_emitter.c`,
  `compiler/src/ir/lowered_ir.c`, `compiler/src/module/import_resolver.c`,
  and `compiler/src/frontend/compile_session.c`; these files are placeholders
  and are not the active pipeline.
- Generics, interfaces, and a formal package/visibility model. The syntax and
  semantics docs describe current behavior, but there is no stable
  compatibility specification.
- A general-purpose HOSC compiler. Compiler 1 does not yet implement dynamic
  loop conditions, variable-backed conditions, collection mutation/iteration,
  general parameterized functions, return values, forward calls, or
  self-compilation.
- A source-level debugger with functioning breakpoints, stepping, stack
  inspection, and variable inspection. The VS Code adapter is launch-only.
- Fine-grained filesystem path/network host policies, process sandboxing, and
  bytecode signatures. Filesystem and network natives currently use coarse
  host opt-in flags.

## Next engineering work

1. Run Windows and macOS CI and verify static libcurl linking where all
   development dependencies are available; incomplete Linux static packages
   now fall back to shared libcurl.
2. Expand automated VM instruction, bytecode boundary, GC stress, and scheduler
   cancellation coverage.
3. Exercise the LSP through a real editor client and add protocol regression
   tests; the VS Code extension currently uses its direct providers.
4. Restore CEF source or remove the optional CEF build surface.
5. Specify generics, visibility, stable module behavior, and ABI/bytecode
   compatibility before treating the language or HBC format as stable.
