# HOSC Semantics (Current Compiler)

This document describes active compiler and VM behavior in this checkout. It
is an implementation reference; the language does not yet have a stable
compatibility specification.

## Values and mutability

Runtime values are nil, booleans, integers, floats, strings, arrays, maps, and
callable function/native references. `var` bindings can be reassigned;
`let`/`const` bindings cannot. Arrays and maps are mutable objects even when
the binding that refers to them is immutable.

The semantic checker tracks `int`, `float`, `string`, `bool`, `void`, `any`,
and error types. Collection values and several native calls are currently
typed as `any`; this is not a complete static type system. Function parameters
and return types are inferred only weakly and no generics or interfaces exist.

## Evaluation

Arithmetic and comparisons evaluate left to right. `&&` and `||` short-circuit.
Integer/integer arithmetic stays integer where supported; mixed numeric
operations produce floating-point values. Division or remainder by zero raises
a runtime error. Conditions use VM truthiness: nil and false are false; other
values are true.

Array indexes are zero-based integers. Map keys must be strings. Reading a
missing map key or out-of-range array index raises a runtime error. `try`/
`catch` catches VM errors and explicit `throw` values. `return`, `break`, and
`continue` unwind through their enclosing control flow.

## Functions, tasks, and imports

Functions have positional arguments and exact arity. `spawn` schedules a
function call as a task; `sleep`, `yield`, and `wait_all` use the current
cooperative scheduler. Task cancellation is not exposed as a language API.

Imports are resolved relative to the importing file, duplicate imports are
loaded once, and the expanded source is compiled as one translation unit.
Package visibility and isolated namespaces are not implemented.

## Runtime bounds

The VM limits an execution to 10,000,000 instructions and managed allocations
to 64 MiB by default. Embedders can override both through `HVMConfig`. Native
calls can perform external I/O and are outside these two VM budgets.
