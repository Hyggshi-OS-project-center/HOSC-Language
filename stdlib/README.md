# HOSC Standard Library

The standard library is a separate set of `.hosc` modules under `stdlib/std/`.
It is implemented in HOSC and imports into a program with dotted module names:

```hosc
import std.array
import std.string
import std.math
import std.collections
import std.file
import std.bytes

func main() {
    print(std_array_unique([3, 1, 3, 2]))
    print(std_string_ends_with("hello.hosc", ".hosc"))
    print(std_math_gcd(24, 18))
    let queue = std_queue_new()
    std_queue_push(queue, "first")
    print(std_queue_pop(queue))
}
```

The compiler searches for `std/array.hosc`, for example, beside the importing
source first. If it is not there, it searches `HOSC_STDLIB_PATH`, then the
`stdlib/` directory selected at CMake configure time. Set `HOSC_STDLIB_PATH` to
override that built-in location. Quoted imports such as `import "local.hosc"`
remain relative to the file that contains the import.

Current modules provide array, string, math, map/stack/queue, byte encoders, and file helpers.
File helpers call filesystem natives, so a host must grant access; for the CLI,
use `hosc run program.hosc --allow-files`. These functions are ordinary HOSC
code; core values and primitive operations remain part of the runtime.
Names use the `std_<module>_` prefix because imports currently flatten modules
into one compilation unit and do not provide qualified namespaces.
