# Changelog

All notable source-derived project changes should be documented here.

## [Unreleased]

### Fixed

- `while`, `break`, `continue` were silently ignored by the bytecode emitter.
- `%`, `&&`, `||` failed to compile; float arithmetic failed at runtime.
- String `==`/`!=` compared object identity instead of content.
- Inner-block variables overwrote outer ones; `switch` bodies were not type-checked.
- Jumps to the end of a function could fail at runtime.
- Unrecognized statements were silently skipped; they are now errors.
- UTF-8 BOM and missing trailing newlines in imported files.

### Added

- Arrays: literals, indexing, index assignment, `len`, `push`, `pop`, with GC support.
- `OP_MOD` opcode, diagnostic `H207`, language feature regression test.

### Documentation

- Rebuilt the root README around the current compiler, VM, runtime, CLI,
  framework, LSP, and VS Code extension layout.
- Added source-derived setup, build, API, architecture, and troubleshooting
  documentation under `docs/`.
- Documented current CLI limits: `fmt` and `test` are stubs, `version` is the
  supported version command, and `build` does not accept `-o`.
- Documented the framework as a separate runtime path from the main HVM
  bytecode pipeline.

### Maintenance

- Identified stale example paths, generated artifacts, checked-in binaries, and
  quality-gate mismatch items for cleanup.

## [0.2.0] - 2026-05-16

### Current Snapshot

- CLI version command reports `HOSC 0.2.0`.
- Native modules are split into `compiler`, `vm`, `runtime`, and `cli` CMake
  targets.
- Bootstrap build produces `hosc.exe`, `hvm.exe`, and `hvm_host.exe`.
- TypeScript LSP server and VS Code extension are present for `.hosc` files.

## [0.1.0]

### Initial Bootstrap

- Added early compiler, bytecode VM, runtime, framework experiments, and helper
  tools.
