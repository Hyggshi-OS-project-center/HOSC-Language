# HOSC Syntax Reference

Covers the HBC compiler (`compiler/`) and the HVM virtual machine (`vm/`).

## 1. Programs

```hosc
package main

func main() {
    print("Hello, HOSC")
}
```

```bash
hosc check file.hosc    # check for errors
hosc run file.hosc      # compile and run
```

- `func main()` is required. Put `package` at the top of the file.
- Only `func`, `import` and `package` belong at the top level. Other statements there are **never run** (warning H208).
- The `;` is optional.

## 2. Lexical elements

Comments: `// line` and `/* block */`.

Names use letters, digits and `_`, cannot start with a digit, and are case-sensitive.

Keywords:

```
package import func return let var const if else while for
break continue switch case default print prints window text true false
```

## 3. Data types

| Type | Example | Notes |
|---|---|---|
| int | `42` | Literals go up to 2147483647; arithmetic is 64-bit |
| float | `3.14`, `1e3` | `print` shows 6 decimal places |
| string | `"a\nb"` | Escapes: `\n \r \t \" \\` |
| raw string | `` `multi-line` `` | No escapes except `` \` `` |
| bool | `true`, `false` | |
| array | `[1, "a", [2]]` | See Arrays |
| nil | | Result of a function that returns no value; there is no `nil` keyword |

In conditions only `false` and `nil` are false. `0` and `""` are **true**.

## 4. Variables

```hosc
var count = 0       // mutable
let name = "HOSC"   // immutable
const MAX = 10      // immutable
count = count + 1
```

A variable must be initialized when declared. A `{ }` block creates a new scope, and an inner variable may shadow an outer one.

## 5. Operators (highest precedence first)

| Operator | Meaning |
|---|---|
| `( )` | Grouping |
| `-x`, `!x` | Negation, logical NOT |
| `*` `/` `%` | Multiply, divide, remainder |
| `+` `-` | Add, subtract |
| `<` `<=` `>` `>=` | Numeric comparison |
| `==` `!=` | Equal, not equal (strings compare by content) |
| `&&` | AND (short-circuit) |
| `\|\|` | OR (short-circuit) |

- int with int gives int (`-7 / 2` is `-3`). If either side is a float, the result is a float.
- `%` works on ints only. Dividing by zero is a runtime error.
- `==` between an int and a float is always `false` (`1 == 1.0`).
- `+` joins a string with a string or number: `"v=" + 1.5`. Joining a string with a bool is an error.
- There is no `+=`, `-=`, `++` or `--`.

## 6. Arrays

```hosc
var a = [10, 20, 30]
a[0] = 5
push(a, 40)          // append
let last = pop(a)    // remove the last item
for (var i = 0; i < len(a); i = i + 1) {
    print(a[i])
}
var grid = [[1, 2], [3, 4]]
grid[1][0] = 9
print(grid)          // [[1, 2], [9, 4]]
```

- Indexes are ints starting at 0. Out of range is a runtime error.
- An array can hold mixed types. Assigning it or passing it to a function **does not copy it**, even with `let`/`const`.
- `==` checks whether both sides are the same array, not equal contents.
- The `[` of an index must be on the same line as the expression before it.
- Strings cannot be indexed yet.

## 7. Printing

```hosc
print("total = " + 10)
print (2 + 3) * 4        // 20
prints[`
  /\_/\
 ( o.o )
`]
```

## 8. Conditionals

```hosc
if n < 0 {
    print("negative")
} else if n == 0 {
    print("zero")
} else {
    print("positive")
}
```

Parentheses are not needed around the condition; `{ }` is required.

```hosc
switch (day) {
    case 1:
        print("One")
    case 2:
        print("Two")
        break          // optional
    default:
        print("Other")
}
```

`switch` requires parentheses. There is **no fall-through**. `break` leaves the `switch`, not the surrounding loop.

## 9. Loops

```hosc
while i < 10 {
    i = i + 1
}

for (var k = 0; k < 5; k = k + 1) {
    if k == 1 { continue }
    if k == 4 { break }
    print(k)
}

for i < 20 {           // condition only
    i = i + 1
}
```

Each of the three parts may be left empty: `for (;;) { ... }`.

## 10. Functions

```hosc
func fact(n) {
    if n <= 1 { return 1 }
    return n * fact(n - 1)
}
```

No type declarations. The argument count must match. Functions can be called before they are defined and can recurse. Each function has at most 256 local variables, including parameters.

## 11. Imports

```hosc
import "utils.hosc"    // path relative to the importing file
import lib.math        // same as lib/math.hosc
```

Each module is loaded once. All modules share one namespace.

## 12. Built-in functions (HVM)

| Function | Notes |
|---|---|
| `print(x)` | Prints one value |
| `len(x)` | Items in an array, or Unicode characters in a string |
| `push(a, x)` | Appends `x` to the array |
| `pop(a)` | Removes and returns the last item; error if empty |
| `audio.play("a.mp3")` | Plays and waits until done; returns `true`/`false` |
| `audio.play({ src: "a.mp3" })` | Config form; only `src` has an effect |

`browser.open` and `text.create` pass `check` but the default HVM cannot run them. `window.create` cannot be parsed because `window` is a keyword.

## 13. GUI scripts (framework)

Files containing `window(`, `text(`, `loop(`, `on_click(`, `on_key(` and similar must be run with `framework/bin/hosc_framework`, not `hosc` (error H003). It is a **separate interpreter** and may not support all of the syntax above. See `framework/examples/`.

## 14. Common error codes

| Code | Meaning |
|---|---|
| H000 | Cannot open a file or import |
| H001 | Missing `func main()` |
| H002 / H104 | Bad syntax / keyword |
| H003 | Framework script |
| H101 | Bad literal (unterminated string, number too large) |
| H201 | Undeclared variable |
| H202 | Duplicate declaration |
| H203 | Reassigning a constant |
| H204 | Wrong operand type |
| H205 / H206 | Unknown function / wrong argument count |
| H207 | Misplaced `break`/`continue` |
| H208 | Warning: code outside a `func` |
| H900 | Internal code generation error |

## 15. Not available yet

Maps, structs/classes, closures, nested functions, global variables, type declarations, keyboard input.