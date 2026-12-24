# HOSC Standard Library

The standard library is a separate set of `.hosc` modules under `stdlib/std/`.
It is implemented in HOSC and imports into a program with dotted module names:

```hosc
import std.array
import std.string
import std.math

func main() {
    print(std_array_unique([3, 1, 3, 2]))
    print(std_string_ends_with("hello.hosc", ".hosc"))
    print(std_math_gcd(24, 18))
}
```

The compiler searches for `std/array.hosc`, for example, beside the importing
source first. If it is not there, it searches `HOSC_STDLIB_PATH`, then the
`stdlib/` directory selected at CMake configure time. Set `HOSC_STDLIB_PATH` to
override that built-in location. Quoted imports such as `import "local.hosc"`
remain relative to the file that contains the import.

Current modules provide basic array, string, and math helpers. These functions
are ordinary HOSC code; core values and primitives remain part of the runtime.
Names use the `std_<module>_` prefix because imports currently flatten modules
into one compilation unit and do not provide qualified namespaces.
