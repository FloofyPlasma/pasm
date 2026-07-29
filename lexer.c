#define _POSIX_C_SOURCE 200809L
#include "lexer.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define INITIAL_CAPACITY 1000

static const char *tokenStrings[] = {
    "instruction",  "register", "immediate", "label", "lparen", "rparen",
    "plus",         "minus",    "star",      "comma", "colon",  "directive",
    "section_name", "keyword",  "eof",       "error"};

static const char *instructions[] = {
    "mov",  "add", "sub",  "xor", "cmp", "jmp", "je",      "jne",
    "call", "ret", "push", "pop", "lea", "nop", "syscall", NULL};

static const char *registers[] = {
    "rax", "rbx", "rcx", "rdx", "rsi", "rdi", "rbp", "rsp", "r8",  "r9",  "r10",
    "r11", "r12", "r13", "r14", "r15", "eax", "ebx", "ecx", "edx", "esi", "edi",
    "rbp", "esp", "al",  "bl",  "cl",  "dl",  "sil", "dil", "bpl", "spl", NULL};

static int is_keyword(const char *word) {
  if (strcmp(word, "section") == 0 || strcmp(word, "global") == 0 ||
      strcmp(word, "extern") == 0 || strcmp(word, "db") == 0 ||
      strcmp(word, "dq") == 0) {
    return 1;
  }
  return 0;
}

static int is_instruction(const char *word) {
  for (int i = 0; instructions[i]; i++) {
    if (strcmp(word, instructions[i]) == 0) {
      return 1;
    }
  }
  return 0;
}

static int is_register(const char *word) {
  for (int i = 0; registers[i]; i++) {
    if (strcmp(word, registers[i]) == 0) {
      return 1;
    }
  }
  return 0;
}

static int is_section_name(const char *word) {
  return strcmp(word, ".text") == 0 || strcmp(word, ".data") == 0 ||
         strcmp(word, ".rodata") == 0 || strcmp(word, ".bss") == 0;
}

static Token make_token(TokenType type, const char *value, int64_t int_value,
                        int line, int col) {
  Token t;
  t.type = type;
  t.value = value ? strdup(value) : NULL;
  t.int_value = int_value;
  t.line = line;
  t.column = col;
  return t;
}

TokenStream *lexer_tokenize(const char *input) {
  TokenStream *stream = malloc(sizeof(TokenStream));
  stream->tokens = malloc(sizeof(Token) * INITIAL_CAPACITY);
  stream->count = 0;
  stream->capacity = INITIAL_CAPACITY;

  int line = 1, col = 1;
  const char *p = input;

  while (*p) {
    if (isspace(*p)) {
      if (*p == '\n') {
        line++;
        col = 1;
      } else {
        col++;
      }
      p++;
      continue;
    }

    if (*p == ';') {
      while (*p && *p != '\n')
        p++;
      continue;
    }

    if (*p == '[') {
      if (stream->count >= stream->capacity) {
        stream->capacity *= 2;
        stream->tokens =
            realloc(stream->tokens, sizeof(Token) & stream->capacity);
      }
      stream->tokens[stream->count++] =
          make_token(TOKEN_LPAREN, "[", 0, line, col);
      p++;
      col++;
      continue;
    }
    if (*p == ']') {
      if (stream->count >= stream->capacity) {
        stream->capacity *= 2;
        stream->tokens =
            realloc(stream->tokens, sizeof(Token) * stream->capacity);
      }
      stream->tokens[stream->count++] =
          make_token(TOKEN_RPAREN, "]", 0, line, col);
      p++;
      col++;
      continue;
    }
    if (*p == '+') {
      if (stream->count >= stream->capacity) {
        stream->capacity *= 2;
        stream->tokens =
            realloc(stream->tokens, sizeof(Token) * stream->capacity);
      }
      stream->tokens[stream->count++] =
          make_token(TOKEN_PLUS, "+", 0, line, col);
      p++;
      col++;
      continue;
    }
    if (*p == '-' && !isdigit(p[1])) {
      if (stream->count >= stream->capacity) {
        stream->capacity *= 2;
        stream->tokens =
            realloc(stream->tokens, sizeof(Token) * stream->capacity);
      }
      stream->tokens[stream->count++] =
          make_token(TOKEN_MINUS, "-", 0, line, col);
      p++;
      col++;
      continue;
    }
    if (*p == '*') {
      if (stream->count >= stream->capacity) {
        stream->capacity *= 2;
        stream->tokens =
            realloc(stream->tokens, sizeof(Token) * stream->capacity);
      }
      stream->tokens[stream->count++] =
          make_token(TOKEN_STAR, "*", 0, line, col);
      p++;
      col++;
      continue;
    }
    if (*p == ',') {
      if (stream->count >= stream->capacity) {
        stream->capacity *= 2;
        stream->tokens =
            realloc(stream->tokens, sizeof(Token) * stream->capacity);
      }
      stream->tokens[stream->count++] =
          make_token(TOKEN_COMMA, ",", 0, line, col);
      p++;
      col++;
      continue;
    }
    if (*p == ':') {
      if (stream->count >= stream->capacity) {
        stream->capacity *= 2;
        stream->tokens =
            realloc(stream->tokens, sizeof(Token) * stream->capacity);
      }
      stream->tokens[stream->count++] =
          make_token(TOKEN_COLON, ":", 0, line, col);
      p++;
      col++;
      continue;
    }

    if (isdigit(*p) || (*p == '-' && isdigit(p[1]))) {
      char *endptr;
      uint64_t value = strtoull(p, &endptr, 0);
      int len = endptr - p;
      char buf[32];
      strncpy(buf, p, len);
      buf[len] = 0;

      if (stream->count >= stream->capacity) {
        stream->capacity *= 2;
        stream->tokens =
            realloc(stream->tokens, sizeof(Token) * stream->capacity);
      }
      stream->tokens[stream->count++] =
          make_token(TOKEN_IMMEDIATE, buf, value, line, col);
      col += len;
      p = endptr;
      continue;
    }

    if (isalpha(*p) || *p == '_' || *p == '.') {
      const char *start = p;
      int start_col = col;
      while (isalnum(*p) || *p == '_' || *p == '.') {
        p++;
        col++;
      }
      int len = p - start;
      char buf[256];
      strncpy(buf, start, len);
      buf[len] = 0;

      Token t;
      if (is_section_name(buf)) {
        t = make_token(TOKEN_SECTION_NAME, buf, 0, line, start_col);
      } else if (is_instruction(buf)) {
        t = make_token(TOKEN_INSTRUCTION, buf, 0, line, start_col);
      } else if (is_register(buf)) {
        t = make_token(TOKEN_REGISTER, buf, 0, line, start_col);
      } else if (is_keyword(buf)) {
        t = make_token(TOKEN_DIRECTIVE, buf, 0, line, start_col);
      } else {
        t = make_token(TOKEN_LABEL, buf, 0, line, start_col);
      }

      if (stream->count >= stream->capacity) {
        stream->capacity *= 2;
        stream->tokens =
            realloc(stream->tokens, sizeof(Token) * stream->capacity);
      }
      stream->tokens[stream->count++] = t;
      continue;
    }

    fprintf(stderr, "Unexpected character: %c at line %d col %d\n", *p, line,
            col);
    p++;
    col++;
  }

  if (stream->count >= stream->capacity) {
    stream->capacity *= 2;
    stream->tokens = realloc(stream->tokens, sizeof(Token) * stream->capacity);
  }
  stream->tokens[stream->count++] = make_token(TOKEN_EOF, NULL, 0, line, col);

  return stream;
}

void lexer_free(TokenStream *stream) {
  if (!stream)
    return;
  for (int i = 0; i < stream->count; i++) {
    if (stream->tokens[i].value) {
      free(stream->tokens[i].value);
    }
  }
  free(stream->tokens);
  free(stream);
}

void lexer_print_tokens(TokenStream *stream) {
  for (int i = 0; i < stream->count; i++) {
    Token *t = &stream->tokens[i];
    fprintf(stderr, "Token %d: type=%s value=%s int=%ld line=%d col=%d\n", i,
            tokenStrings[t->type], t->value ? t->value : "(null)", t->int_value,
            t->line, t->column);
  }
}
