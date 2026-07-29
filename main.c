#include "lexer.h"
#include "parser.h"
#include "elf_writer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_INPUT 1024 * 1024

int main(int argc, char *argv[]) {
  (void)argc;
  (void)argv;

  char *buffer = malloc(MAX_INPUT);
  int total_read = 0;
  int bytes_read;

  while ((bytes_read = fread(buffer + total_read, 1, MAX_INPUT - total_read,
                             stdin)) > 0) {
    total_read += bytes_read;
    if (total_read >= MAX_INPUT) {
      fprintf(stderr, "Error: Input too large (max %d bytes)\n", MAX_INPUT);
      free(buffer);
      return 1;
    }
  }
  buffer[total_read] = 0;

  TokenStream *tokens = lexer_tokenize(buffer);
  lexer_print_tokens(tokens);

  Parser *parser = parser_create(tokens);
  if (!parser_parse(parser)) {
    fprintf(stderr, "Parse error\n");
    parser_free(parser);
    lexer_free(tokens);
    free(buffer);
    return 1;
  }

  ELFWriter* elf = elf_writer_create(1024 * 1024);
  if (!elf_write(elf, parser)) {
    fprintf(stderr, "ELF write error\n");
    elf_writer_free(elf);
    parser_free(parser);
    lexer_free(tokens);
    free(buffer);
    return 1;
  }

  fwrite(elf->buffer, 1, elf->offset, stdout);
  fflush(stdout);

  elf_writer_free(elf);
  parser_free(parser);
  lexer_free(tokens);
  free(buffer);

  return 0;
}
