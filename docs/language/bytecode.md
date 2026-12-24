# HOSC Bytecode

The current on-disk format uses magic `HBC0`, version `0.1`, and native
endianness/structure layout. It is a development format and is not guaranteed
to be portable across architectures or compatible across releases.

Bootstrap `.hbc` layout:

1. `HBCFileHeader`
2. string table
3. constant pool
4. global symbol table
5. function table
6. code blob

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
