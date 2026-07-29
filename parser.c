#define _POSIX_C_SOURCE 200809L
#include "parser.h"
#include "encoder.h"
#include "lexer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

Parser *parser_create(TokenStream *tokens) {
  Parser *p = malloc(sizeof(Parser));
  p->tokens = tokens;
  p->current_token = 0;
  p->current_section = 0;
  p->current_offset = 0;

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

static Token *current_token(Parser *p) {
  if (p->current_token >= p->tokens->count) {
    return NULL;
  }
  return &p->tokens->tokens[p->current_token];
}

static void advance(Parser *p) { p->current_token++; }

static int section_name_to_id(const char *name) {
  if (strcmp(name, ".text") == 0)
    return 0;
  if (strcmp(name, ".data") == 0)
    return 1;
  if (strcmp(name, ".rodata") == 0)
    return 2;
  return -1;
}

static Symbol *add_symbol(Parser *p, const char *name, int is_extern,
                          int is_global) {
  if (p->symbol_count >= p->symbol_capacity) {
    p->symbol_capacity *= 2;
    p->symbols = realloc(p->symbols, sizeof(Symbol) & p->symbol_capacity);
  }

  Symbol *sym = &p->symbols[p->symbol_count++];
  sym->name = strdup(name);
  sym->offset = is_extern ? -1 : p->current_offset;
  sym->section = p->current_section;
  sym->is_extern = is_extern;
  sym->is_global = is_global;

  return sym;
}

static int instruction_size(const char *mnemonic) {
  // Rough estimates for now :3
  if (strcmp(mnemonic, "nop") == 0)
    return 1;
  if (strcmp(mnemonic, "ret") == 0)
    return 1;
  if (strcmp(mnemonic, "syscall") == 0)
    return 2;
  // evil average number,,
  return 5;
}

static int parser_pass1(Parser *p) {
  fprintf(stderr, "[PASS 1] Collecting symbols and labels\n");

  while (p->current_token < p->tokens->count) {
    Token *t = current_token(p);

    if (t->type == TOKEN_EOF)
      break;

    if (t->type == TOKEN_DIRECTIVE) {
      const char *directive = t->value;
      advance(p);

      if (strcmp(directive, "section") == 0) {
        Token *section_tok = current_token(p);
        if (!section_tok || section_tok->type != TOKEN_SECTION_NAME) {
          fprintf(stderr, "Error: Expected section name\n");
          return 0;
        }
        int sec = section_name_to_id(section_tok->value);
        if (sec == -1) {
          fprintf(stderr, "Error: Unknown section %s\n", section_tok->value);
          return 0;
        }
        p->current_section = sec;
        p->current_offset = 0;
        advance(p);
        fprintf(stderr, "  Section: %s (id=%d)\n", section_tok->value, sec);
      } else if (strcmp(directive, "global") == 0) {
        Token *name_tok = current_token(p);
        if (!name_tok || name_tok->type != TOKEN_LABEL) {
          fprintf(stderr, "Error: Expected label after global\n");
          return 0;
        }
        add_symbol(p, name_tok->value, 0, 1);
        advance(p);
        fprintf(stderr, "  Global: %s\n", name_tok->value);
      } else if (strcmp(directive, "extern") == 0) {
        Token *name_tok = current_token(p);
        if (!name_tok || name_tok->type != TOKEN_LABEL) {
          fprintf(stderr, "Error: Expected label after extern\n");
          return 0;
        }
        add_symbol(p, name_tok->value, 1, 0);
        advance(p);
        fprintf(stderr, "  Extern: %s\n", name_tok->value);
      }
    } else if (t->type == TOKEN_LABEL) {
      int next_idx = p->current_token + 1;
      if (next_idx < p->tokens->count &&
          p->tokens->tokens[next_idx].type == TOKEN_COLON) {
        add_symbol(p, t->value, 0, 0);
        fprintf(stderr, "  Label: %s at offset %d\n", t->value,
                p->current_offset);
        advance(p);
        advance(p);
        continue;
      }
      advance(p);
    }

    else if (t->type == TOKEN_INSTRUCTION) {
      int size = instruction_size(t->value);
      fprintf(stderr, "  Instruction: %s (est. %d bytes)\n", t->value, size);
      p->current_offset += size;
      advance(p);

      while (p->current_token < p->tokens->count) {
        Token *op = current_token(p);
        if (!op || op->type == TOKEN_EOF)
          break;
        if (op->type == TOKEN_DIRECTIVE || op->type == TOKEN_SECTION_NAME)
          break;
        if (op->type == TOKEN_LABEL) {
          int next_idx = p->current_token + 1;
          if (next_idx < p->tokens->count &&
              p->tokens->tokens[next_idx].type == TOKEN_COLON) {
            break;
          }
        }
        if (op->type == TOKEN_INSTRUCTION)
          break;
        advance(p);
      }
    } else {
      advance(p);
    }
  }

  return 1;
}

static int parse_operands(Parser *p, Instruction *instr) {
  instr->operand_count = 0;

  while (p->current_token < p->tokens->count && instr->operand_count < 2) {
    Token *t = current_token(p);
    if (!t || t->type == TOKEN_EOF)
      break;

    if (t->type == TOKEN_INSTRUCTION || t->type == TOKEN_LABEL ||
        t->type == TOKEN_DIRECTIVE || t->type == TOKEN_SECTION_NAME) {
      if (t->type == TOKEN_LABEL) {
        int next_idx = p->current_token + 1;
        if (next_idx < p->tokens->count &&
            p->tokens->tokens[next_idx].type == TOKEN_COLON) {
          break; // Label definition
        }
        // Operand (label reference)
      } else {
        break;
      }
    }

    if (t->type == TOKEN_COMMA) {
      advance(p);
      continue;
    }

    Operand *op = &instr->operands[instr->operand_count];

    if (t->type == TOKEN_REGISTER) {
      op->type = OPERAND_REGISTER;
      op->reg_name = t->value;
      advance(p);
    } else if (t->type == TOKEN_IMMEDIATE) {
      op->type = OPERAND_IMMEDIATE;
      op->immediate = t->int_value;
      advance(p);
    } else if (t->type == TOKEN_LABEL) {
      op->type = OPERAND_LABEL;
      op->label_name = t->value;
      advance(p);
    } else if (t->type == TOKEN_LPAREN) {
      // Memory operand [...]
      op->type = OPERAND_MEMORY;
      advance(p); // skip [

      // Parse memory: [base + index*scale + disp]
      // Just skipping to ending for now
      while (p->current_token < p->tokens->count) {
        Token *mem_t = current_token(p);
        if (mem_t->type == TOKEN_RPAREN) {
          advance(p);
          break;
        }
        advance(p);
      }
    } else {
      advance(p);
      continue;
    }

    instr->operand_count++;
  }

  return instr->operand_count;
}

static int parser_pass2(Parser *p) {
  fprintf(stderr, "\n[PASS 2] Encoding instructions\n");

  p->current_token = 0;
  p->current_section = 0;
  p->current_offset = 0;
  p->instr_count = 0;
  p->text_size = 0;

  Encoder *encoder = encoder_create(1024 * 1024);

  while (p->current_token < p->tokens->count) {
    Token *t = current_token(p);

    if (t->type == TOKEN_EOF)
      break;

    if (t->type == TOKEN_DIRECTIVE) {
      advance(p);
      if (current_token(p))
        advance(p);
      continue;
    }

    if (t->type == TOKEN_LABEL) {
      int next_idx = p->current_token + 1;
      if (next_idx < p->tokens->count &&
          p->tokens->tokens[next_idx].type == TOKEN_COLON) {
        advance(p);
        advance(p);
      } else {
        advance(p);
      }
      continue;
    }

    if (t->type == TOKEN_INSTRUCTION) {
      Instruction instr;
      instr.mnemonic = t->value;
      instr.offset = p->current_offset;
      advance(p);

      parse_operands(p, &instr);

      int encoded_size = encode_instruction(encoder, &instr, p);
      if (encoded_size <= 0) {
        fprintf(stderr, "Error encoding instruction: %s\n", instr.mnemonic);
        encoder_free(encoder);
        return 0;
      }

      instr.size = encoded_size;
      p->current_offset += encoded_size;

      fprintf(stderr, "  %s: offset=%d size=%d\n", instr.mnemonic, instr.offset,
              instr.size);

      if (p->instr_count < p->instr_capacity) {
        p->instructions[p->instr_count++] = instr;
      }
    } else {
      advance(p);
    }
  }

  p->text_size = encoder->offset;
  memcpy(p->text_section, encoder->buffer, p->text_size);

  encoder_free(encoder);
  return 1;
}

int parser_parse(Parser *p) {
  if (!parser_pass1(p)) {
    fprintf(stderr, "Pass 1 failed\n");
    return 0;
  }

  fprintf(stderr, "\n[SYMBOLS COLLECTED]\n");
  for (int i = 0; i < p->symbol_count; i++) {
    Symbol *sym = &p->symbols[i];
    fprintf(stderr, "  %s: offset=%d section=%d extern=%d global=%d\n",
            sym->name, sym->offset, sym->section, sym->is_extern,
            sym->is_global);
  }

  if (!parser_pass2(p)) {
    fprintf(stderr, "Pass 2 failed\n");
    return 0;
  }

  fprintf(stderr, "\n[PARSING COMPLETE]\n");
  fprintf(stderr, "  .text size: %d bytes\n", p->text_size);
  fprintf(stderr, "  Instructions: %d\n", p->instr_count);

  fwrite(p->text_section, sizeof(uint8_t), p->text_size, stdout);
  fflush(stdout);

  return 1;
}
