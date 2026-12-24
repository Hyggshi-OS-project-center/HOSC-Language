add_library(hosc_compiler STATIC
  src/diag/diagnostic.c
  src/arena.c
  src/ast_utils.c
  src/lexer.c
  src/parser.c
  src/sema/symbol_table.c
  src/sema/type_checker.c
  src/frontend/pipeline.c
)

# The structured frontend directories contain design placeholders. The active
# implementation is the root lexer/parser plus the compile pipeline above.

target_include_directories(hosc_compiler
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/vm/include
)

target_compile_definitions(hosc_compiler PRIVATE
  HOSC_DEFAULT_STDLIB_DIR="${CMAKE_SOURCE_DIR}/stdlib"
)
