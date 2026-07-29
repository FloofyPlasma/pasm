#include "parser.h"
#include <stdio.h>
#include <stdlib.h>

Parser *parser_create(TokenStream *tokens) {
  Parser *p = malloc(sizeof(Parser));
  p->symbols = malloc(sizeof(Symbol) * 1000);
  p->symbol_count = 0;
  p->symbol_capacity = 1000;
  p->instructions = malloc(sizeof(Instruction) * 10000);
  p->instr_count = 0;
  p->instr_capacity = 10000;
  p->text_section = malloc(1024 * 1024);
  p->text_size = 0;
  return p;
}

void parser_free(Parser *p) {
  if (!p)
    return;
  free(p->symbols);
  free(p->instructions);
  free(p->text_section);
  free(p);
}

int parser_parse(Parser *p) {
  fprintf(stderr, "TODO");
  return 0;
}
