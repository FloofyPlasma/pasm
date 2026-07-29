#ifndef ENCODER_H
#define ENCODER_H

#include "parser.h"
#include <stdint.h>

typedef struct {
  uint8_t *buffer;
  int offset;
  int capacity;
} Encoder;

Encoder *encoder_create(int capacity);
void encoder_free(Encoder *e);

int encode_instruction(Encoder *e, Instruction *instr, Parser *p);

int reg_code(const char *reg_name);
uint8_t rex_byte(int has_w, int has_r, int has_x, int has_b);
uint8_t modrm_byte(int mod, int reg, int rm);
uint8_t sib_byte(int scale, int index, int base);

#endif
