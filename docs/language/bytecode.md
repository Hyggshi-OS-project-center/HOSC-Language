# HOSC Bytecode

The current writer emits portable magic `HBC1`, version `1.0`, with little-
endian integer fields and no C-structure padding. The loader continues to accept
legacy `HBC0` version `0.1` files using the original host-layout encoding.

Bootstrap `.hbc` layout:

The 36-byte HBC1 header is: magic (4 bytes), major/minor (u16 each), then flags,
string count, constant count, global count, function count, code size, and entry
function index (u32 each). Flags must be zero.

Sections follow in this order:

1. Strings: u32 byte length followed by UTF-8 bytes (no trailing NUL).
2. Constants: u8 tag; int and float payloads are 8 bytes, string references
   are u32 indices. Integer and IEEE-754 float payloads are little-endian.
3. Globals: u32 name-string index and u8 mutability flag.
4. Functions: u32 name index; u16 arity, local count, max stack, and flags;
   u32 code offset and code size.
5. Code blob: `code_size` raw opcode bytes.

`std.bytes` and the opt-in `write_bytes` native provide the HOSC-side building
blocks for this format. Bytecode validation remains mandatory after loading.

Current executable opcode slice:

- `OP_CONSTANT`
- `OP_GET_GLOBAL`
- `OP_CALL`
- `OP_POP`
- `OP_RETURN`

The VM verifier checks function/code ranges, opcode values, operand lengths,
constant/global/local indices, function arity/local bounds, and branch target
ranges before execution. There is no cryptographic signature or trust
verification for `.hbc` files.
