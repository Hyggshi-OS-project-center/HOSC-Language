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
| map | `{"name": "An"}` | See Maps |
| nil | `nil` | "No value"; also what a function without `return` gives |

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
- `+=` `-=` `*=` `/=` `%=` `++` `--` are statements, not values: `x = y++` is not allowed. The left side is a name or `name[index]` (both simple).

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

## 7. Maps

```hosc
var user = {"name": "An", "age": 20}
user["age"] += 1           // change
user["city"] = "Hue"       // add
if has(user, "city") { remove(user, "city") }
for key in keys(user) {
    print(key + ": " + user[key])
}
```

- Keys are strings. Values can be anything.
- Reading a missing key is an error; check with `has` or use `try`.
- `keys` returns keys in the order they were added. `len` counts the entries.
- Like arrays, maps are not copied on assignment, and `==` checks for the same map.
- `{` starts a map only where a value is expected. There is no `user.name` form.

## 8. JSON

```hosc
let data = json.parse(`{"name": "An", "scores": [8, 9], "email": null}`)
print(data["name"])
print(data["email"] == nil)          // true
data["scores"][0] = 10
let encoded = json.stringify(data)
print(encoded)                       // {"name":"An","scores":[10,9],"email":null}
```

| JSON | HOSC |
|---|---|
| object | map |
| array | array |
| string | string |
| number | int; float if it has `.` or an exponent, or is too big for an int |
| `true`, `false` | bool |
| `null` | `nil` |

- Write JSON text in backquotes so the double quotes need no escaping.
- Invalid input is an error you can catch; the message gives the byte position.
- `json.stringify` writes compact text. It rejects values that contain themselves, NaN and infinity.
- Nesting is limited to 128 levels, and `\u0000` is not supported.

## 9. Tasks

`spawn` runs a function as its own task. Tasks take turns on a single thread.

```hosc
func count(name, log) {
    for (var i = 1; i <= 3; i++) {
        push(log, name + i)
        yield()                 // let other tasks run
    }
}

func main() {
    var log = []
    spawn count("a", log)
    spawn count("b", log)
    wait_all()
    print(log)                  // ["a1", "b1", "a2", "b2", "a3", "b3"]
}
```

- A task switches only at `yield()`, `sleep(ms)`, `wait_all()`, `gui.show()` or an HTTP request. A long loop without them blocks everything else.
- **The program ends when `main` returns**, so call `wait_all()` to let tasks finish.
- Tasks return nothing; share results through an array or map.
- An uncaught error in any task stops the program. `try` works inside a task.
- `input()`, file functions and `audio.play` still block all tasks.

## 10. HTTP

```hosc
let response = http.get("https://example.com")
print(response["status"])
print(response["body"])
let sent = http.post("https://example.com/api", json.stringify({"a": 1}), "application/json")
```

- The result is a map with `status` and `body`. A 404 is a normal result; only a failed connection is an error.
- Only `http` and `https` are allowed. Redirects are followed, the timeout is 30 s and the body limit is 16 MB. Binary responses are not supported.
- Only the calling task waits. In a `gui.*` app, `spawn` the request so the window stays responsive.
- Needs libcurl when building. Without it, the call reports an error.

## 11. Printing

```hosc
print("total = " + 10)
print (2 + 3) * 4        // 20
prints[`
  /\_/\
 ( o.o )
`]
```

## 12. Conditionals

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

## 13. Loops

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

`for x in list` visits each item of an array:

```hosc
for name in ["a", "b"] {
    print(name)
}
```

It works on arrays only. `x` is a copy of the item, so assigning to it does not change the array.

## 14. Functions

```hosc
func fact(n) {
    if n <= 1 { return 1 }
    return n * fact(n - 1)
}
```

No type declarations. The argument count must match. Functions can be called before they are defined and can recurse. Each function has at most 256 local variables, including parameters.

## 15. Imports

```hosc
import "utils.hosc"    // path relative to the importing file
import lib.math        // same as lib/math.hosc
```

Each module is loaded once. All modules share one namespace.

## 16. Built-in functions (HVM)

| Function | Notes |
|---|---|
| `print(x)` | Prints one value |
| `len(x)` | Items in an array or map, or Unicode characters in a string |
| `has(m, key)`, `keys(m)`, `remove(m, key)` | Maps; `remove` returns `false` if the key was absent |
| `push(a, x)` | Appends `x` to the array |
| `pop(a)` | Removes and returns the last item; error if empty |
| `str(x)`, `int(x)`, `float(x)` | Convert; a bad number is an error |
| `substr(s, start, count)`, `find(s, part)` | Positions count characters; `find` gives -1 if absent |
| `split(s, sep)`, `join(a, sep)`, `replace(s, old, new)` | Split, join, replace |
| `upper(s)`, `lower(s)`, `trim(s)` | `upper`/`lower` change ASCII letters only, not accented ones |
| `abs` `min` `max` `floor` `ceil` `round` | `floor`, `ceil`, `round` return an int |
| `sqrt(x)`, `pow(a, b)` | Return a float |
| `random()`, `random_int(low, high)` | 0 to 1; or an int including both ends. Not for security |
| `json.parse(s)`, `json.stringify(v)` | See JSON |
| `yield()`, `sleep(ms)`, `wait_all()` | See Tasks |
| `http.get(url)`, `http.post(url, body, type)` | See HTTP |
| `input(prompt)` | Read one line; error at end of input |
| `read_file(path)`, `write_file(path, text)`, `file_exists(path)` | Paths are relative to the working directory |
| `read_bytes(path)`, `write_bytes(path, bytes)` | File opt-in required; byte arrays are limited to 1 MiB |
| `bytes_of_string(s)` | UTF-8 bytes as an integer array |
| `audio.play("a.mp3")` | Plays and waits until done; returns `true`/`false` |
| `audio.play({ src: "a.mp3" })` | Config form; only `src` has an effect |

`browser.open` and `text.create` pass `check` but the default HVM cannot run them. `window.create` cannot be parsed because `window` is a keyword.

## 17. GUI apps (framework)

A script that calls `gui.*` runs in `hosc_framework` with the **full language**:

```bash
hosc_framework run framework/examples/counter_app.hosc
```

```hosc
func main() {
    gui.open("Demo", 320, 200)
    var count = 0
    while gui.running() {
        gui.clear([24, 28, 40])
        gui.label(20, 20, count, [255, 255, 255])
        if gui.button(20, 60, 100, 40, "+1") { count++ }
        gui.show()
    }
}
```

| Function | Purpose |
|---|---|
| `gui.open(title, width, height)` | Open the window; `false` if there is no display |
| `gui.running()` | Read input for this frame; `false` once the window closes |
| `gui.clear(color)` | Start a frame and fill the background |
| `gui.rect(x, y, w, h, color)` | Filled rectangle |
| `gui.label(x, y, text, color)` | Text or number |
| `gui.button(x, y, w, h, text)` | Draw a button; `true` when clicked |
| `gui.image(x, y, w, h, path)` | Image, path relative to the script |
| `gui.show()` | Display the frame and wait about 16 ms |
| `gui.width()`, `gui.height()` | Current window size; use them so the layout follows resizing |
| `gui.close()` | Make `gui.running()` return `false` |
| `gui.mouse_x()`, `gui.mouse_y()`, `gui.mouse_down()` | Mouse state |
| `gui.key()` | Key code pressed this frame, or 0. Codes differ between Windows and X11 |

A color is `[r, g, b]`, 0 to 255. These functions need `hosc_framework` built with CMake; `hosc run` does not provide them.

**Older command scripts** (`window(...)`, `text(...)`, `loop()`) still run as before. That interpreter has no variables, `if` or functions.

File and network functions are disabled by default. CLI users can enable them with `hosc run --allow-files` and `hosc run --allow-network`; embedders opt in through `HoscRuntimeOptions.allow_files` and `allow_network`.

## 18. Errors

```hosc
func divide(a, b) {
    if b == 0 { throw "cannot divide by zero" }
    return a / b
}

func main() {
    try {
        print(divide(1, 0))
    } catch err {
        print("Problem: " + err)
    }
}
```

- `try` catches both `throw` and runtime errors, including ones inside called functions. A runtime error arrives as its message string.
- `throw` accepts a value. To re-throw, write `throw err`.
- There is no `finally`.
- An uncaught error stops the program and reports the file, line and function.

## 19. Common error codes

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

## 20. Not available yet

Structs/classes, closures, nested functions, global variables, type declarations, parallel threads.
