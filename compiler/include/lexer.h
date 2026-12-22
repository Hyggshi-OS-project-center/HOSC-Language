/*
 * File: compiler\include\lexer.h
 * Purpose: HOSC source file.
 */

#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#include "token.h"

Token *lexer_tokenize(const char *source);
void free_tokens(Token* tokens);
const char *lexer_get_last_error(void);
void lexer_get_last_error_span(int *line, int *column);
#ifdef __cplusplus
}
#endif
