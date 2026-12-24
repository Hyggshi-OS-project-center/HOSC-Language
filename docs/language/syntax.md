# HOSC Syntax (Current Compiler)

This is the source-derived syntax reference for the active CMake compiler.
It records the implemented subset and is not a promise of compatibility for
future language versions. The parser is `compiler/src/parser.c`.

## Program structure

```hosc
package main
import "relative/module.hosc"
import std.array

func main() {
    print("Hello, HOSC")
}
```

`package` and `import` declarations are optional to the parser. Compiled
programs require a zero-argument `func main()` entry point. Imports are
expanded before parsing and compiled into one unit. Quoted imports resolve
relative to the file containing the import. Dotted imports such as `std.array`
resolve beside that file first, then under `HOSC_STDLIB_PATH`, then under the
standard-library directory selected at CMake configure time. The current
standard library is written in HOSC under `stdlib/std/`; see
[`../../stdlib/README.md`](../../stdlib/README.md).

## Declarations and statements

Functions use `func name(parameters) { ... }`. Parameters have no declared
types. Local declarations use `var`, `let`, or `const`; `var` is mutable while
`let` and `const` are immutable. Supported statements include assignment,
`print`, `prints[...]`, `if`/`else`, `while`, C-style and collection `for`,
`switch`/`case`/`default`, `return`, `break`, `continue`, `try`/`catch`,
`throw`, and `spawn`.

Semicolons are optional at statement boundaries. Both braced and selected
single-statement control-flow bodies are accepted.

## Expressions

The compiler supports integer and floating-point literals, strings, booleans,
`nil`, identifiers, calls, unary `-` and `!`, arithmetic, comparisons,
equality, `&&`, `||`, arrays, maps with string keys, indexing, and compound
assignment/increment forms. Function calls may be recursive.

Example:

```hosc
func sum_to(n) {
    var sum = 0
    for (var i = 1; i <= n; i++) { sum += i }
    return sum
}
```

Generics, interfaces, user-defined type declarations, and typed parameters are
not part of the current grammar.
