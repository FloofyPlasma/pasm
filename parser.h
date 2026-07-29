#ifndef PARSER_H
#define PARSER_H

#include "lexer.h"
#include <stdint.h>

typedef enum {
  OPERAND_REGISTER,
  OPERAND_IMMEDIATE,
  OPERAND_MEMORY,
  OPERAND_LABEL
} OperandType;

typedef struct {
  OperandType type;
  char *reg_name;     // For REGISTER
  uint64_t immediate; // FOR IMMEDIATE
  char *label_name;   // FOR LABEL
  // Memory: [base + index * scale + disp]
  char *mem_base;
  char *mem_index;
  int mem_scale;
  int64_t mem_disp;
} Operand;

typedef struct {
  char *mnemonic;
  Operand operands[2];
  int operand_count;
  int offset;        // Offset in .text section
  int size;          // Encoded size in bytes
  int reloc_offset;  // Offset of relocation in instruction (if applicable)
  char *reloc_label; // Label name for relocation (if applicable)
} Instruction;

typedef struct {
  char *name;
  int offset;  // Offset in its section
  int section; // 0=.text, 1=.data, 2=.rodata
  int is_global;
  int is_extern;
  int strtab_offset; // Offset in ELF string table
} Symbol;

typedef struct {
  TokenStream *tokens;
  int current_token;
  int current_section; // 0=.text, 1=.data, 2=.rodata
  int current_offset;  // Offset within current section

  Symbol *symbols;
  int symbol_count;
  int symbol_capacity;
  Instruction *instructions;
  int instr_count;
  int instr_capacity;
  uint8_t *text_section;
  int text_size;
} Parser;

Parser *parser_create(TokenStream *token);
void parser_free(Parser *p);
int parser_parse(Parser *p);

#endif
