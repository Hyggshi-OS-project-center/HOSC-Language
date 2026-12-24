# Compiler 1 prototype

`compiler1.hosc` is the first compiler written in HOSC and compiled by the
active C Stage 0. It reads a HOSC source file, tokenizes it, parses a narrow
grammar, constructs a small AST map, and emits portable HBC1 bytecode.
The implemented grammar is recorded in [`GRAMMAR.ebnf`](GRAMMAR.ebnf).

Supported source grammar is currently an optional `package main` followed by
`func main() { print(expression) ... }` statements. The expression parser
handles integer arithmetic with precedence, comparisons, booleans, unary `-`/
`!`, and parentheses. It also emits integer arrays and string-keyed maps with
integer values. Strings containing backslash escapes remain unsupported. The
`hello`, `multi_print`, `arrays`, and `map_literal` fixtures are checked by
`hosc_compiler1_smoke`.

Control flow currently includes literal-boolean `while` with one string print
in its body and `if true/false` with one string print in each branch. The
full loop/local-variable fixture remains Stage 0-only. Function declarations
currently allow helpers before `main` with string parameters; each
helper body is one `print(string-or-parameter)` and calls are inlined. Return
values, forward calls, and general function bodies are not implemented. The
EBNF lists syntax; helper-name resolution, call arity, and parameter/string
compatibility are semantic checks in the prototype.

This is a bootstrap prototype, not a general-purpose compiler. It does not yet
compile its own source. Expand one language feature at a time and add it to the
shared `tests/self_hosting/corpus/` before claiming Stage 2 self-hosting.
