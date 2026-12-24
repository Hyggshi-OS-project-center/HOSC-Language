# HOSC Source-Derived Snapshot

This document describes the repository as it exists in the current source tree. It is intentionally grounded in:

- `CMakeLists.txt` and per-module `CMakeLists.txt`
- `tools/build.ps1`
- the current CLI sources in `cli/hosc/src`
- the compiler/runtime/VM public headers and entry points
- direct command checks against the bootstrap binaries already present in the repo

## What This Repo Is Right Now

HOSC is currently a bootstrap-stage language toolchain with four core native modules:

- `compiler/`: emits HOSC bytecode via `hosc_compiler`
- `vm/`: defines and executes the HVM bytecode machine
- `runtime/`: loads bytecode, creates the VM, and hosts executable entry points
- `cli/`: exposes the bootstrap `hosc` command

There is also a separate `framework/` subtree for GUI/event demos. It is not the same pipeline as `hosc -> bytecode -> hvm`.

## Build Graph

Top-level CMake builds these targets:

- `hosc_compiler` static library from `compiler/`
- `hvm` static library from `vm/`
- `hosc_runtime` static library from `runtime/`
- `hosc` executable from `cli/`
- `hvm_host` executable from `runtime/src/entry/main_host.c`

`tests/` is added when `HOSC_BUILD_TESTS=ON` and currently registers twelve CTest cases, including lexer/parser/semantic, bytecode/GC/import, byte I/O, the self-hosting corpus, Compiler 1 smoke, CLI, formatter, and language-feature regressions.

## Bootstrap Build Script

`tools/build.ps1` is the most concrete build path in this repo today.

It:

1. Compiles C sources with GCC.
2. Produces static libraries under `build/bootstrap/lib/`.
3. Produces executables under `build/bootstrap/bin/`.
4. Copies those executables into `tools/bin/` for legacy tooling compatibility.

Expected synced binaries:

- `tools/bin/hosc.exe`
- `tools/bin/hvm.exe`
- `tools/bin/hvm_host.exe`

Note that the current bootstrap script does not build `hosc-compiler.exe`.

## Command Surface That Actually Exists

The CLI entry point is `cli/hosc/src/main.c`.

Supported commands:

- `hosc run <file.hosc> [-o out.hbc] [--keep] [--allow-files] [--allow-network]`
- `hosc build <file.hosc>`
- `hosc check <file.hosc>`
- `hosc fmt <file.hosc>`
- `hosc test`
- `hosc version`

Observed behavior from the checked-in bootstrap binary:

- `hosc version` works and prints `hosc 0.1.0-bootstrap`
- `hosc check <file>` works for supported bootstrap input
- `hosc build <file>` writes `<file>.hbc`
- `hosc run <file>` compiles in memory and executes on HVM
- `hosc fmt <file>` normalizes indentation, trailing whitespace, and line endings; formatter behavior has a CTest regression
- `hosc test` is a stub and currently tells the user to use CTest
- `hosc --version` is supported
- `hosc build <file> -o <path>` writes bytecode to the requested path

## Compiler Reality

The public compiler API is exposed through `compiler/include/hosc_compiler_api.h`.

The active CMake compiler path uses `compiler/src/parser.c` for parsing and
`compiler/src/frontend/pipeline.c` for import expansion, semantic checking,
and bytecode generation. It supports functions, control flow, collections,
exceptions, tasks, and standard built-ins. The similarly named structured
frontend files under `compiler/src/parser/`, `compiler/src/ir/`,
`compiler/src/codegen/`, `compiler/src/module/`, and
`compiler/src/frontend/compile_session.c` remain placeholders or transitional
files and are not the active implementation.

Current bootstrap diagnostics include:

- `H000`: source file could not be read (`cannot open source file`) or import resolution failed (`failed to resolve import`)
- `H001`: missing `func main()` entry point
- `H002`: general syntax parse error (fixed 2026-07-31: previously could surface uninitialized heap garbage as the message and `1:1` as a bogus location when a parse function returned `NULL` without calling `parser_set_error`; `parser_create` now zero-initializes the `Parser` struct)
- `H003`: framework script detected, should be run through `framework/bin/hosc_framework.exe`
- `H104`: unknown keyword or keyword typo with recommendation (`did you mean 'var'?`) and token underline (`^~~~~`)
- `H201`: undeclared identifier with closest match recommendation
- `H202`: duplicate symbol declaration in same scope
- `H203`: assignment to `const` symbol
- `H204`: type mismatch in binary operator (e.g. `string - int`)
- `H205`: calling a non-function identifier or unknown function
- `H206`: function argument count mismatch
- `H900`: bytecode emission or allocation failure

`compiler/src/sema/type_checker.c` implements a two-pass semantic analyzer with a nested scope symbol table.


## Runtime and VM Flow

The runtime API lives in `runtime/include/hosc_runtime_api.h`.

Execution path:

1. `hosc run` calls `hosc_compile_file(...)`
2. when compilation succeeds, `hosc_runtime_run_bytecode(...)` creates an `HVM`
3. `hvm_execute(...)` runs the bytecode
4. the runtime reports `runtime error: ...` if the VM returns non-zero

`hvm_host` is a minimal bytecode host that runs `hosc_runtime_run_file(<file.hbc>, NULL)`.

## Verified Examples

Plain bootstrap example:

- `framework/examples/Hello.hosc`

Source:

```hosc
package main

func main() {
    print("Hello World!")
}
```

Verified commands:

```powershell
.\tools\bin\hosc.exe version
.\tools\bin\hosc.exe check .\framework\examples\Hello.hosc
.\tools\bin\hosc.exe build .\framework\examples\Hello.hosc
.\tools\bin\hosc.exe run .\framework\examples\Hello.hosc
```

Framework example:

- `framework/examples/hello_world_window.hosc`

Verified command:

```powershell
.\framework\bin\hosc_framework.exe run .\framework\examples\hello_world_window.hosc
```

This path initializes the separate framework runtime and opens a Win32 window when available.

## Framework Boundary

`framework/` is built by the top-level CMake file as a separate executable and
can also be built through its standalone makefile/script.

It has its own:

- source files under `framework/src/`
- include files under `framework/include/`
- docs under `framework/docs/`
- executable `framework/bin/hosc_framework.exe`

Use it for scripts containing GUI/event markers such as:

- `window(...)`
- `text(...)`
- `loop(...)`
- `pump_events(...)`
- `on_click(...)`
- `on_key(...)`
- `on_mouse_move(...)`
- `win32_message_box(...)`

The bootstrap compiler explicitly detects these markers and redirects the user to the framework runner.

## Editor Tooling Status

The repository also contains:

- `lsp/`: standalone Node LSP server source
- `vscode-extension/`: a VS Code extension with editor integrations implemented in the extension source
- `tools/hosc_ide.py`: a PyQt5 mini IDE

Current caveats derived from source:

- `vscode-extension/` contains direct TypeScript editor integrations and can invoke `hosc check` for diagnostics
- `hosc fmt` is implemented in the CLI and covered by a formatter regression test

- `tools/hosc_ide.py` still references older example locations such as `examples/level_a`

That means editor support exists in structure, but the bootstrap CLI surface does not yet fully satisfy all editor expectations.

## Documentation Trust Order

When docs disagree, trust them in this order:

1. source files and headers
2. `tools/build.ps1`
3. runnable binaries in `tools/bin/` and `framework/bin/`
4. this snapshot
5. older reference docs

## Short Status Summary

The codebase already has a clean module split and a runnable bootstrap path. What it does not yet have is feature parity between the documented language surface, the editor tooling, and the current bootstrap compiler implementation.
