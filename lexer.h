#ifndef LEXER_H
#define LEXER_H

#include <stdint.h>

typedef enum {
  TOKEN_INSTRUCTION = 0,
  TOKEN_REGISTER,
  TOKEN_IMMEDIATE,
  TOKEN_LABEL,
  TOKEN_LPAREN, // [
  TOKEN_RPAREN, // ]
  TOKEN_PLUS,
  TOKEN_MINUS,
  TOKEN_STAR, // *
  TOKEN_COMMA,
  TOKEN_COLON,
  TOKEN_DIRECTIVE,    // section, global, extern
  TOKEN_SECTION_NAME, // .text, .data, .rodata
  TOKEN_KEYWORD,      // db, dq, etc.
  TOKEN_EOF,
  TOKEN_ERROR
} TokenType;

typedef struct {
  TokenType type;
  char *value;
  uint64_t int_value;
  int line;
  int column;
} Token;

typedef struct {
  Token *tokens;
  int count;
  int capacity;
} TokenStream;

TokenStream *lexer_tokenize(const char *input);
void lexer_free(TokenStream *stream);
void lexer_print_tokens(TokenStream *stream);

#endif
