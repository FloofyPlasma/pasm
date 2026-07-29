#define _POSIX_C_SOURCE 200809L
#include "encoder.h"
#include "parser.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

Encoder *encoder_create(int capacity) {
  Encoder *e = malloc(sizeof(Encoder));
  e->buffer = malloc(capacity);
  e->offset = 0;
  e->capacity = capacity;
  return e;
}

void encoder_free(Encoder *e) {
  if (!e)
    return;
  free(e->buffer);
  free(e);
}

// TODO: This doesn't property handle different register sizes yet.
// i.e it treats al and rax as the same.
int reg_code(const char *reg_name) {
  if (!reg_name)
    return -1;

  if (strcmp(reg_name, "rax") == 0)
    return 0;
  if (strcmp(reg_name, "rcx") == 0)
    return 1;
  if (strcmp(reg_name, "rdx") == 0)
    return 2;
  if (strcmp(reg_name, "rbx") == 0)
    return 3;
  if (strcmp(reg_name, "rsp") == 0)
    return 4;
  if (strcmp(reg_name, "rbp") == 0)
    return 5;
  if (strcmp(reg_name, "rsi") == 0)
    return 6;
  if (strcmp(reg_name, "rdi") == 0)
    return 7;
  if (strcmp(reg_name, "r8") == 0)
    return 8;
  if (strcmp(reg_name, "r9") == 0)
    return 9;
  if (strcmp(reg_name, "r10") == 0)
    return 10;
  if (strcmp(reg_name, "r11") == 0)
    return 11;
  if (strcmp(reg_name, "r12") == 0)
    return 12;
  if (strcmp(reg_name, "r13") == 0)
    return 13;
  if (strcmp(reg_name, "r14") == 0)
    return 14;
  if (strcmp(reg_name, "r15") == 0)
    return 15;

  if (strcmp(reg_name, "eax") == 0)
    return 0;
  if (strcmp(reg_name, "ecx") == 0)
    return 1;
  if (strcmp(reg_name, "edx") == 0)
    return 2;
  if (strcmp(reg_name, "ebx") == 0)
    return 3;
  if (strcmp(reg_name, "esp") == 0)
    return 4;
  if (strcmp(reg_name, "ebp") == 0)
    return 5;
  if (strcmp(reg_name, "esi") == 0)
    return 6;
  if (strcmp(reg_name, "edi") == 0)
    return 7;

  if (strcmp(reg_name, "al") == 0)
    return 0;
  if (strcmp(reg_name, "cl") == 0)
    return 1;
  if (strcmp(reg_name, "dl") == 0)
    return 2;
  if (strcmp(reg_name, "bl") == 0)
    return 3;
  if (strcmp(reg_name, "spl") == 0)
    return 4;
  if (strcmp(reg_name, "bpl") == 0)
    return 5;
  if (strcmp(reg_name, "sil") == 0)
    return 6;
  if (strcmp(reg_name, "dil") == 0)
    return 7;

  return -1;
}

// REX prefix byte (0x40 + flags)
// https://en.wikipedia.org/wiki/REX_prefix
uint8_t rex_byte(int has_w, int has_r, int has_x, int has_b) {
  // I can probably encode these has hex, but the bits feel more clear.
  uint8_t rex = 0b01000000;

  if (has_w)
    rex |= 0b00001000;
  if (has_r)
    rex |= 0b00000100;
  if (has_x)
    rex |= 0b00000010;
  if (has_b)
    rex |= 0b00000001;

  return rex;
}

// ModR/M byte: mod(2) reg(3) rm(3)
// https://en.wikipedia.org/wiki/ModR/M
uint8_t modrm_byte(int mod, int reg, int rm) {
  return ((mod & 0x3) << 6) | ((reg & 0x7) << 3) | (rm & 0x7);
}

// SIB byte: scale(2) index(3) base(3)
uint8_t sib_byte(int scale, int index, int base) {
  return ((scale & 0x3) << 6) | ((index & 0x7) << 3) | (base & 0x7);
}

static void emit_byte(Encoder *e, uint8_t byte) {
  if (e->offset < e->capacity) {
    e->buffer[e->offset++] = byte;
  }
}

static void emit_bytes(Encoder *e, const uint8_t *bytes, int count) {
  for (int i = 0; i < count; i++) {
    emit_byte(e, bytes[i]);
  }
}

// Encode mov r64, imm64
// Opcode: B8 + (reg & 7), extended by REX.W for 64-bit and REX.B for r8-r15
static int encode_mov_r64_imm64(Encoder *e, int dst_reg, uint64_t imm) {
  int start = e->offset;
  // Always need REX.W for 64-bit register
  emit_byte(e, rex_byte(1, 0, 0, dst_reg >= 8));

  emit_byte(e, 0xB8 + (dst_reg & 0x7));

  // Emit 64-bit immediate (little-endian)
  emit_byte(e, (imm >> 0) & 0xFF);
  emit_byte(e, (imm >> 8) & 0xFF);
  emit_byte(e, (imm >> 16) & 0xFF);
  emit_byte(e, (imm >> 24) & 0xFF);
  emit_byte(e, (imm >> 32) & 0xFF);
  emit_byte(e, (imm >> 40) & 0xFF);
  emit_byte(e, (imm >> 48) & 0xFF);
  emit_byte(e, (imm >> 56) & 0xFF);

  return e->offset - start;
}

// Encode mov r64, r64
// Opcode: 48 89 /r
static int encode_mov_r64_r64(Encoder *e, int dst, int src) {
  int start = e->offset;

  int needs_rex = (dst >= 8) || (src >= 8);
  if (needs_rex) {
    emit_byte(e, rex_byte(1, src >= 8, 0, dst >= 8));
  } else {
    emit_byte(e, 0x48); // REX.W
  }

  emit_byte(e, 0x89); // MOV r/m64, r64
  emit_byte(e, modrm_byte(3, src & 0x7, dst & 0x7));

  return e->offset - start;
}

// Encode xor r64, r64
// Opcode: 48 31 /r
static int encode_xor_r64_r64(Encoder *e, int dst, int src) {
  int start = e->offset;

  int needs_rex = (dst >= 8) || (src >= 8);
  if (needs_rex) {
    emit_byte(e, rex_byte(1, src >= 8, 0, dst >= 8));
  } else {
    emit_byte(e, 0x48);
  }

  emit_byte(e, 0x31); // XOR r/m64, r64
  emit_byte(e, modrm_byte(3, src & 0x7, dst & 0x7));

  return e->offset - start;
}

// Encode ret
// Opcode: c3
static int encode_ret(Encoder *e) {
  int start = e->offset;
  emit_byte(e, 0xc3);
  return e->offset - start;
}

// Encode nop
// Opcode: 90
static int encode_nop(Encoder *e) {
  int start = e->offset;
  emit_byte(e, 0x90);
  return e->offset - start;
}

// Encode syscall
// Opcode: 0F 05
static int encode_syscall(Encoder *e) {
  int start = e->offset;
  emit_byte(e, 0x0F);
  emit_byte(e, 0x05);
  return e->offset - start;
}

// Encode call rel32 (near call)
// Opcode: E8 rel32
// Sets out_reloc_offset to absolute position of rel32 field
static int encode_call_rel32(Encoder *e, int32_t rel_offset,
                             int *out_reloc_offset) {
  int start = e->offset;
  emit_byte(e, 0xE8);
  *out_reloc_offset = e->offset; // Position of immediate field

  emit_byte(e, (rel_offset >> 0) & 0xFF);
  emit_byte(e, (rel_offset >> 8) & 0xFF);
  emit_byte(e, (rel_offset >> 16) & 0xFF);
  emit_byte(e, (rel_offset >> 24) & 0xFF);

  return e->offset - start;
}

// Encode jmp rel32
// Opcode: E9 rel32
static int encode_jmp_rel32(Encoder *e, int32_t rel_offset,
                            int *out_reloc_offset) {
  int start = e->offset;
  emit_byte(e, 0xE9);
  *out_reloc_offset = e->offset;

  emit_byte(e, (rel_offset >> 0) & 0xFF);
  emit_byte(e, (rel_offset >> 8) & 0xFF);
  emit_byte(e, (rel_offset >> 16) & 0xFF);
  emit_byte(e, (rel_offset >> 24) & 0xFF);

  return e->offset - start;
}

// Encode je rel32 (jump if equal)
// Opcode: 0F 84 rel32
static int encode_je_rel32(Encoder *e, int32_t rel_offset,
                           int *out_reloc_offset) {
  int start = e->offset;
  emit_byte(e, 0x0F);
  emit_byte(e, 0x84);
  *out_reloc_offset = e->offset;

  emit_byte(e, (rel_offset >> 0) & 0xFF);
  emit_byte(e, (rel_offset >> 8) & 0xFF);
  emit_byte(e, (rel_offset >> 16) & 0xFF);
  emit_byte(e, (rel_offset >> 24) & 0xFF);

  return e->offset - start;
}

// Encode jne rel32 (jump if not equal)
// Opcode: 0F 85 rel32
static int encode_jne_rel32(Encoder *e, int32_t rel_offset,
                            int *out_reloc_offset) {
  int start = e->offset;
  emit_byte(e, 0x0F);
  emit_byte(e, 0x85);
  *out_reloc_offset = e->offset;

  emit_byte(e, (rel_offset >> 0) & 0xFF);
  emit_byte(e, (rel_offset >> 8) & 0xFF);
  emit_byte(e, (rel_offset >> 16) & 0xFF);
  emit_byte(e, (rel_offset >> 24) & 0xFF);

  return e->offset - start;
}

// Encode push r64
// Opcode: 50 + reg
static int encode_push_r64(Encoder *e, int reg) {
  int start = e->offset;

  if (reg >= 8) {
    emit_byte(e, rex_byte(0, 0, 0, 1));
  }

  emit_byte(e, 0x50 + (reg & 0x7));

  return e->offset - start;
}

// Encode pop r64
// Opcode: 58 + reg
static int encode_pop_r64(Encoder *e, int reg) {
  int start = e->offset;

  if (reg >= 8) {
    emit_byte(e, rex_byte(0, 0, 0, 1));
  }

  emit_byte(e, 0x58 + (reg & 0x7));

  return e->offset - start;
}

// Encode instruction and return offset of relocation field (if any)
// Returns: encoded size, with instr->reloc_offset set if relocation needed
int encode_instruction(Encoder *e, Instruction *instr, Parser *p) {
  if (!instr || !instr->mnemonic) {
    return -1;
  }

  const char *mnem = instr->mnemonic;

  if (strcmp(mnem, "nop") == 0) {
    return encode_nop(e);
  } else if (strcmp(mnem, "ret") == 0) {
    return encode_ret(e);
  } else if (strcmp(mnem, "syscall") == 0) {
    return encode_syscall(e);
  } else if (strcmp(mnem, "mov") == 0) {
    if (instr->operand_count != 2) {
      fprintf(stderr, "Error: mov requires 2 operands\n");
      return -1;
    }

    Operand *dst = &instr->operands[0];
    Operand *src = &instr->operands[1];

    // mov r64, imm64
    if (dst->type == OPERAND_REGISTER && src->type == OPERAND_IMMEDIATE) {
      int reg = reg_code(dst->reg_name);
      if (reg == -1) {
        fprintf(stderr, "Error: Invalid register %s\n", dst->reg_name);
        return -1;
      }
      return encode_mov_r64_imm64(e, reg, src->immediate);
    }
    // mov r64, r64
    else if (dst->type == OPERAND_REGISTER && src->type == OPERAND_REGISTER) {
      int dst_reg = reg_code(dst->reg_name);
      int src_reg = reg_code(src->reg_name);
      if (dst_reg == -1 || src_reg == -1) {
        fprintf(stderr, "Error: Invalid reigster\n");
        return -1;
      }
      return encode_mov_r64_r64(e, dst_reg, src_reg);
    } else {
      fprintf(stderr, "Error: Unsupported mov operand types\n");
      return -1;
    }
  } else if (strcmp(mnem, "xor") == 0) {
    if (instr->operand_count != 2) {
      fprintf(stderr, "Error: xor requires 2 operands\n");
      return -1;
    }

    Operand *dst = &instr->operands[0];
    Operand *src = &instr->operands[1];

    if (dst->type == OPERAND_REGISTER && src->type == OPERAND_REGISTER) {
      int dst_reg = reg_code(dst->reg_name);
      int src_reg = reg_code(src->reg_name);
      if (dst_reg == -1 || src_reg == -1) {
        fprintf(stderr, "Error: Invalid register\n");
        return -1;
      }
      return encode_xor_r64_r64(e, dst_reg, src_reg);
    } else {
      fprintf(stderr, "Error: Unsupported xor operand types\n");
      return -1;
    }
  } else if (strcmp(mnem, "push") == 0) {
    if (instr->operand_count != 1) {
      fprintf(stderr, "Error: push requires 1 operand\n");
      return -1;
    }

    Operand *op = &instr->operands[0];
    if (op->type == OPERAND_REGISTER) {
      int reg = reg_code(op->reg_name);
      if (reg == -1) {
        fprintf(stderr, "Error: Invalid register\n");
        return -1;
      }
      return encode_push_r64(e, reg);
    } else {
      fprintf(stderr, "Error: Unsupported push operand type\n");
      return -1;
    }
  } else if (strcmp(mnem, "pop") == 0) {
    if (instr->operand_count != 1) {
      fprintf(stderr, "Error: pop requires 1 operand\n");
      return -1;
    }

    Operand *op = &instr->operands[0];
    if (op->type == OPERAND_REGISTER) {
      int reg = reg_code(op->reg_name);
      if (reg == -1) {
        fprintf(stderr, "Error: Invalid register\n");
        return -1;
      }
      return encode_pop_r64(e, reg);
    } else {
      fprintf(stderr, "Error: Unsupported pop operand type\n");
      return -1;
    }
  } else if (strcmp(mnem, "call") == 0 || strcmp(mnem, "jmp") == 0 ||
             strcmp(mnem, "je") == 0 || strcmp(mnem, "jne") == 0) {
    // Relative jumps/calls with label operands

    if (instr->operand_count != 1) {
      fprintf(stderr, "Error: %s requires 1 operand\n", mnem);
      return -1;
    }

    int reloc_offset = 0;
    int result = 0;

    if (strcmp(mnem, "call") == 0) {
      result = encode_call_rel32(e, 0, &reloc_offset);
    } else if (strcmp(mnem, "jmp") == 0) {
      result = encode_jmp_rel32(e, 0, &reloc_offset);
    } else if (strcmp(mnem, "je") == 0) {
      result = encode_je_rel32(e, 0, &reloc_offset);
    } else { // jne
      result = encode_jne_rel32(e, 0, &reloc_offset);
    }

    instr->reloc_offset = reloc_offset;
    if (instr->operand_count > 0 && instr->operands[0].type == OPERAND_LABEL) {
      instr->reloc_label = instr->operands[0].label_name;
    }

    return result;
  } else if (strcmp(mnem, "add") == 0 || strcmp(mnem, "sub") == 0 ||
             strcmp(mnem, "cmp") == 0) {
    // Placeholder
    fprintf(stderr, " (placeholder: %s encoded as nop)\n", mnem);
    return encode_nop(e);
  } else if (strcmp(mnem, "lea") == 0) {
    // Placeholder
    fprintf(stderr, "  (placeholder: lea encoded as nop\n");
    return encode_nop(e);
  } else {
    fprintf(stderr, "Error: Unsupported instruction: %s\n", mnem);
    return -1;
  }
}
