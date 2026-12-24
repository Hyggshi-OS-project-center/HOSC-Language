# Troubleshooting

This file lists issues observed from the current repository layout and scripts.

## `gcc` or `ar` Is Not Found

Install MinGW and ensure the binary directory is on `PATH`.

```powershell
gcc --version
ar --version
```

Then rerun:

```powershell
.\tools\build.ps1
```

## `hosc-compiler.exe` Is Missing

`tools/build.ps1` currently builds static libraries, `hosc.exe`, and
`hvm_host.exe`, then syncs:

- `tools/bin/hosc.exe`
- `tools/bin/hvm.exe`
- `tools/bin/hvm_host.exe`

It does not currently build `tools/bin/hosc-compiler.exe`. Any script or doc
that requires that binary should be updated or the binary target should be
reintroduced intentionally.

## `hosc --version` Fails

Use:

```powershell
.\tools\bin\hosc.exe version
```

The current CLI accepts both `version` and `--version`.

## Choose a Bytecode Output Path

`build` accepts an optional output path:

```powershell
.\tools\bin\hosc.exe build path\to\file.hosc
```

Without `-o`, the compiler writes bytecode next to the source. Use `-o` to
choose another path:

```powershell
.\tools\bin\hosc.exe build path\to\file.hosc -o build\out.hbc
```

## `hosc fmt --check` Reports Formatting Required

Run `hosc fmt <file.hosc>` to normalize indentation and line endings. Use
`hosc fmt <file.hosc> -o <output.hosc>` to write the formatted result elsewhere.

## `hosc test` Fails

This is expected in the bootstrap build:

```text
hosc test: use CTest for the bootstrap build
```

Use CTest instead:

```powershell
cmake -S . -B build/cmake -G Ninja
cmake --build build/cmake
ctest --test-dir build/cmake --output-on-failure
```

## Framework Script Fails in `hosc.exe`

GUI scripts are not run through the main compiler pipeline. Use the framework
runner:

```powershell
.\framework\build.ps1
.\framework\bin\hosc_framework.exe run .\framework\examples\hello_world_window.hosc
```

## Stale Example Paths

The current `examples/` directory is empty in this workspace snapshot, while
older docs and scripts may still refer to:

- `examples/hello_world/hello.hosc`
- `examples/level_a/hello.hosc`
- `framework/examples/window.hosc`
- `framework/examples/smoke.hosc`

Verified current examples include:

- `framework/examples/Hello.hosc`
- `framework/examples/hello_world_window.hosc`
- `framework/examples/Music.hosc`
- `framework/examples/Easter_Egg.hosc`

## `error H002:` Shows Garbage Text Instead of a Message

If a parse error prints unreadable/garbage bytes as the message, with the
location stuck at `1:1` regardless of where the real problem is, e.g.:

```text
hello.hosc:1:1: error H002:
@nRx\
// Hello World in HOSC
^
```

This was a real bug: `parser_create()` in `compiler/src/parser.c` allocated
the `Parser` struct with `malloc` and never zeroed it, so `error_message`,
`error_line`, and `error_column` started as uninitialized heap memory. Any
parse function that returned `NULL` without calling `parser_set_error(...)`
first (e.g. the `prints[...]` missing-`[` path) leaked that garbage straight
to the diagnostic output.

**Fixed 2026-07-31:** `parser_create()` now zero-initializes the struct and
defaults the location to `1:1` only as an intentional fallback; the
`prints[...]` path now calls `parser_set_error(...)` instead of returning
silently. If you still see this, rebuild against the current `parser.c` —
older binaries built before the fix will still show the garbage.

## LSP Cannot Find `hosc.exe`

Build the native CLI first:

```powershell
.\tools\build.ps1
```

Then either ensure `tools/bin/hosc.exe` is discoverable from the workspace or set
`hosc.executablePath` in VS Code.

## Cleanup Suggestions

The scan found these cleanup candidates:

| Item | Reason |
| --- | --- |
| Generated build directories | `build/`, `framework/build/`, and `vscode-extension/out/` should be treated as generated artifacts. The standalone `lsp/` server runs directly from source. |
| Checked-in binaries | `tools/bin/*.exe` and `framework/bin/hosc_framework.exe` may be useful locally but should be intentionally managed before public release. |
| Empty `examples/` directory | Either restore canonical examples or update all tests/docs to use `framework/examples/Hello.hosc`. |
| Stale framework examples | Some older project history references `window.hosc` and `smoke.hosc`, which are absent in this snapshot. |
| Older generated outputs | Regenerate local `.hbc` files and binaries after source changes instead of treating them as source of truth. |
| Older language references | `HOSC_QUICK_REFERENCE.md` and `HOSC_SYNTAX_REFERENCE.md` may describe aspirational syntax. Keep them clearly marked until compiler support catches up. |
