#ifndef ELF_WRITER_H
#define ELF_WRITER_H

#include "parser.h"
#include <stdint.h>

typedef struct {
    uint8_t* buffer;
    int offset;
    int capacity;
} ELFWriter;

ELFWriter* elf_writer_create(int capacity);
void elf_writer_free(ELFWriter* m);

int elf_write(ELFWriter* w, Parser*p);

#endif
