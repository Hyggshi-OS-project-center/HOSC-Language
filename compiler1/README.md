# Compiler 1 prototype

`compiler1.hosc` is the first compiler written in HOSC and compiled by the
active C Stage 0. It reads a HOSC source file, tokenizes it, parses a narrow
grammar, constructs a small AST map, and emits portable HBC1 bytecode.

Supported source grammar is currently an optional `package main` followed by
`func main() { print("literal-or-integer") ... }` statements. It supports
multiple print statements, optional semicolons, and one integer addition per
print expression. It also emits integer arrays and string-keyed maps with
integer values. Strings containing backslash escapes, negative integers, and
other operators are rejected. The `hello`, `multi_print`, `arrays`, and
`map_literal` fixtures are checked by `hosc_compiler1_smoke`.

Control flow currently includes literal-boolean `while` with one string print
in its body and `if true/false` with one string print in each branch. The
full loop/local-variable fixture remains Stage 0-only.

This is a bootstrap prototype, not a general-purpose compiler. It does not yet
compile its own source. Expand one language feature at a time and add it to the
shared `tests/self_hosting/corpus/` before claiming Stage 2 self-hosting.
