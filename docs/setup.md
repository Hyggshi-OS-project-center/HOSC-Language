# Setup Guide

This guide covers the current repository layout and toolchain requirements.

## Supported Platforms

Linux and Windows are the validated targets. GitHub Actions builds and tests
both. macOS is not covered by CI and is not a verified target.

| Platform | Compiler, VM, CLI | GUI framework |
| --- | --- | --- |
| Linux | Built and tested with CMake | X11 when development libraries are found; console fallback otherwise. A graphical session is needed for visible windows. |
| Windows | Built and tested with CMake | Native Win32 backend. |
| macOS | Not verified by CI | No native macOS backend; GUI support is unverified. |

## Build Tools

| Tool | Used by | Notes |
| --- | --- | --- |
| CMake 3.20+ and a C11 compiler | Recommended build on Linux and Windows | Builds compiler, VM, runtime, CLI, framework, and tests. |
| PowerShell 5.1+ | `tools/build.ps1`, `framework/build.ps1`, quality gate | Optional Windows-oriented helper scripts. |
| MinGW GCC | Optional Windows toolchain | `gcc` and `ar` must be on `PATH` when using the PowerShell scripts. |
| Node.js 20+ | `vscode-extension/` | Required only to build editor tooling. |
| VS Code 1.85+ | `vscode-extension/` | Required only to run or package the extension. |

No Python virtual environment is required for the core build. Python helper
tools exist under `tools/`, including `hosc_ide.py` and `vscode_mini.py`.

## CMake Setup (Linux and Windows)

```sh
cmake -S . -B build/cmake -DHOSC_BUILD_TESTS=ON
cmake --build build/cmake --parallel
ctest --test-dir build/cmake --output-on-failure
```

On Linux, install X11 development files to build the graphical backend. Without
them, `hosc_framework` uses the console fallback.

## Optional PowerShell Toolchain (Windows)

Install MinGW and verify the compiler:

```powershell
gcc --version
ar --version
```

Build the bootstrap native tools:

```powershell
.\tools\build.ps1
```

Expected synchronized binaries:

```text
tools/bin/hosc.exe
tools/bin/hvm.exe
tools/bin/hvm_host.exe
```

## Framework Setup

The framework is a separate GUI/event runtime included in the top-level CMake
build. Run the generated executable with a GUI example:

```sh
build/cmake/bin/hosc_framework run framework/examples/counter_app.hosc
```

With a multi-configuration generator, the executable may be under
`build/cmake/bin/Debug/` or `build/cmake/bin/Release/`.

Framework assets used by examples are stored in `framework/examples/asset/`.

## Editor Tooling Setup

Run the standalone LSP with `npm start --prefix lsp`. Set `HOSC_EXECUTABLE`
if `hosc` is not on `PATH`.

Build the VS Code extension:

```powershell
Push-Location vscode-extension
npm install
npm run build
Pop-Location
```

The extension can auto-detect `hosc`/`hosc.exe` from `PATH` or workspace build
outputs. Set `hosc.executablePath` if needed; for GUI programs, set
`hosc.frameworkPath` when the framework executable is not beside `hosc` or on
`PATH`.

## First Verification

Linux (single-configuration CMake generator):

```sh
build/cmake/bin/hosc version
build/cmake/bin/hosc check framework/examples/Hello.hosc
build/cmake/bin/hosc run framework/examples/Hello.hosc
```

With a multi-configuration generator, use `build/cmake/bin/Debug/hosc`.

Windows PowerShell:

```powershell
.\tools\bin\hosc.exe version
.\tools\bin\hosc.exe check .\framework\examples\Hello.hosc
.\tools\bin\hosc.exe run .\framework\examples\Hello.hosc
```

The current version command prints `HOSC 0.3.1` from
`cli/hosc/src/command_version.c`.
