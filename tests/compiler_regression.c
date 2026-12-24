#include "hosc_compiler_api.h"
#include "hosc_type_checker.h"
#include "lexer.h"
#include "parser.h"

#include <stdio.h>
#include <string.h>

static int fail(const char* message) {
    fprintf(stderr, "FAIL: %s\n", message);
    return 1;
}

static int test_lexer_and_parser(void) {
    const char* source = "package main\nfunc main() { print(1 + 2) }";
    Token* tokens = lexer_tokenize(source);
    ASTNode* ast;
    int ok;
    if (!tokens) return fail("lexer should tokenize a valid function");
    ok = tokens[0].type == TOKEN_PACKAGE && tokens[1].type == TOKEN_IDENTIFIER;
    free_tokens(tokens);
    if (!ok) return fail("lexer should identify package tokens");
    ast = parser_parse(source);
    if (!ast) return fail("parser should build a program AST");
    ok = ast->type == AST_PROGRAM && ast->data.program.declarations != NULL;
    free_ast(ast);
    ast_release_arena();
    return ok ? 0 : fail("parser should return a non-empty program AST");
}

static int test_semantic_diagnostic(void) {
    const char* source = "package main\nfunc main() { prnt(1) }";
    HoscCompileOptions options = {0};
    HoscCompileResult result = hosc_compile_memory("semantic.hosc", source, strlen(source), &options);
    int ok = !result.success && result.diagnostics && result.diagnostics->count > 0 &&
             strcmp(result.diagnostics->items[0].code, "H205") == 0;
    hosc_compile_result_free(&result);
    return ok ? 0 : fail("unknown function should produce an H205 semantic diagnostic");
}

int main(void) {
    return test_lexer_and_parser() + test_semantic_diagnostic();
}
