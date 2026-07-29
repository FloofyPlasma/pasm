#define _POSIX_C_SOURCE 200809L
#include "elf_writer.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <elf.h>

ELFWriter* elf_writer_create(int capacity) {
    ELFWriter* w = malloc(sizeof(ELFWriter));
    w->buffer = malloc(capacity);
    w->offset = 0;
    w->capacity = capacity;
    return w;
}

void elf_writer_free(ELFWriter* w) {
    if (!w) return;
    free(w->buffer);
    free(w);
}

static void emit_byte(ELFWriter* w, uint8_t byte) {
    if (w->offset < w->capacity) {
        w->buffer[w->offset++] = byte;
    }
}

static void emit_bytes(ELFWriter* w, const uint8_t* bytes, int count) {
    for (int i = 0; i < count; i++) {
        emit_byte(w, bytes[i]);
    }
}

static void emit_u16le(ELFWriter* w, uint16_t val) {
    emit_byte(w, (val >> 0) & 0xFF);
    emit_byte(w, (val >> 8) & 0xFF);
}

static void emit_u32le(ELFWriter* w, uint32_t val) {
    emit_byte(w, (val >> 0) & 0xFF);
    emit_byte(w, (val >> 8) & 0xFF);
    emit_byte(w, (val >> 16) & 0xFF);
    emit_byte(w, (val >> 24) & 0xFF);
}

static void emit_u64le(ELFWriter* w, uint64_t val) {
    emit_byte(w, (val >> 0) & 0xFF);
    emit_byte(w, (val >> 8) & 0xFF);
    emit_byte(w, (val >> 16) & 0xFF);
    emit_byte(w, (val >> 24) & 0xFF);
    emit_byte(w, (val >> 32) & 0xFF);
    emit_byte(w, (val >> 40) & 0xFF);
    emit_byte(w, (val >> 48) & 0xFF);
    emit_byte(w, (val >> 56) & 0xFF);
}

// Build string table from symbols
static char* build_string_table(Parser* p, int* out_size) {
    // String table: null byte at start, then all symbol names
    int size = 1;  // null byte
    for (int i = 0; i < p->symbol_count; i++) {
        size += strlen(p->symbols[i].name) + 1;
    }
    
    char* strtab = malloc(size);
    strtab[0] = 0;  // null byte
    int offset = 1;
    
    for (int i = 0; i < p->symbol_count; i++) {
        int len = strlen(p->symbols[i].name);
        strcpy(strtab + offset, p->symbols[i].name);
        p->symbols[i].strtab_offset = offset;  // Store offset for later
        offset += len + 1;
    }
    
    *out_size = size;
    return strtab;
}

int elf_write(ELFWriter* w, Parser* p) {
    fprintf(stderr, "\n[ELF WRITER] Writing ELF file\n");
    
    // Build string tables
    int strtab_size = 0;
    char* strtab = build_string_table(p, &strtab_size);
    
    // Build section header string table
    static const char shstrtab_data[] =
    "\0"
    ".text\0"
    ".strtab\0"
    ".symtab\0"
    ".shstrtab\0";

int shstrtab_size = sizeof(shstrtab_data);
    
    // Calculate offsets
    int ehdr_size = sizeof(Elf64_Ehdr);
    int text_offset = ehdr_size;
    int strtab_offset = text_offset + p->text_size;
    int symtab_offset = strtab_offset + strtab_size;
    int shstrtab_offset = symtab_offset + (p->symbol_count + 1) * sizeof(Elf64_Sym);
    int shdr_offset = shstrtab_offset + shstrtab_size;
    
    fprintf(stderr, "  .text offset=%d size=%d\n", text_offset, p->text_size);
    fprintf(stderr, "  .strtab offset=%d size=%d\n", strtab_offset, strtab_size);
    fprintf(stderr, "  .symtab offset=%d\n", symtab_offset);
    fprintf(stderr, "  .shstrtab offset=%d size=%d\n", shstrtab_offset, shstrtab_size);
    fprintf(stderr, "  Section headers offset=%d\n", shdr_offset);
    
    // Write ELF Header
    w->offset = 0;
    Elf64_Ehdr ehdr;
    memset(&ehdr, 0, sizeof(ehdr));
    
    ehdr.e_ident[EI_MAG0] = ELFMAG0;
    ehdr.e_ident[EI_MAG1] = ELFMAG1;
    ehdr.e_ident[EI_MAG2] = ELFMAG2;
    ehdr.e_ident[EI_MAG3] = ELFMAG3;
    ehdr.e_ident[EI_CLASS] = ELFCLASS64;
    ehdr.e_ident[EI_DATA] = ELFDATA2LSB;
    ehdr.e_ident[EI_VERSION] = EV_CURRENT;
    ehdr.e_ident[EI_OSABI] = ELFOSABI_SYSV;
    ehdr.e_ident[EI_ABIVERSION] = 0;
    
    ehdr.e_type = ET_REL;
    ehdr.e_machine = EM_X86_64;
    ehdr.e_version = EV_CURRENT;
    ehdr.e_entry = 0;
    ehdr.e_phoff = 0;
    ehdr.e_shoff = shdr_offset;
    ehdr.e_flags = 0;
    ehdr.e_ehsize = sizeof(Elf64_Ehdr);
    ehdr.e_phentsize = 0;
    ehdr.e_phnum = 0;
    ehdr.e_shentsize = sizeof(Elf64_Shdr);
    ehdr.e_shnum = 5;
    ehdr.e_shstrndx = 4;
    
    // Emit header bytes manually (little-endian)
    emit_bytes(w, ehdr.e_ident, 16);
    emit_u16le(w, ehdr.e_type);
    emit_u16le(w, ehdr.e_machine);
    emit_u32le(w, ehdr.e_version);
    emit_u64le(w, ehdr.e_entry);
    emit_u64le(w, ehdr.e_phoff);
    emit_u64le(w, ehdr.e_shoff);
    emit_u32le(w, ehdr.e_flags);
    emit_u16le(w, ehdr.e_ehsize);
    emit_u16le(w, ehdr.e_phentsize);
    emit_u16le(w, ehdr.e_phnum);
    emit_u16le(w, ehdr.e_shentsize);
    emit_u16le(w, ehdr.e_shnum);
    emit_u16le(w, ehdr.e_shstrndx);
    
    // Write .text section
    w->offset = text_offset;
    emit_bytes(w, p->text_section, p->text_size);
    
    // Write .strtab section
    w->offset = strtab_offset;
    emit_bytes(w, (uint8_t*)strtab, strtab_size);
    
    // Write .symtab section
    // ELF requires locals before globals, sh_info marks the boundary
    w->offset = symtab_offset;
    
    // Null symbol entry (always first, always local)
    Elf64_Sym null_sym;
    memset(&null_sym, 0, sizeof(null_sym));
    emit_u32le(w, null_sym.st_name);
    emit_byte(w, null_sym.st_info);
    emit_byte(w, null_sym.st_other);
    emit_u16le(w, null_sym.st_shndx);
    emit_u64le(w, null_sym.st_value);
    emit_u64le(w, null_sym.st_size);
    
    int local_count = 1;  // null symbol counts as local
    
    // Write local symbols first
    for (int i = 0; i < p->symbol_count; i++) {
        Symbol* sym = &p->symbols[i];
        if (sym->is_global) continue;  // Skip globals for now
        
        Elf64_Sym sym_entry;
        memset(&sym_entry, 0, sizeof(sym_entry));
        
        sym_entry.st_name = sym->strtab_offset;
        sym_entry.st_other = 0;
        sym_entry.st_size = 0;
        
        if (sym->is_extern) {
            sym_entry.st_shndx = SHN_UNDEF;
            sym_entry.st_info = ELF64_ST_INFO(STB_GLOBAL, STT_NOTYPE);
            sym_entry.st_value = 0;
        } else {
            sym_entry.st_shndx = 1;  // .text section
            sym_entry.st_value = sym->offset >= 0 ? sym->offset : 0;
            sym_entry.st_info = ELF64_ST_INFO(STB_LOCAL, STT_NOTYPE);
        }
        
        emit_u32le(w, sym_entry.st_name);
        emit_byte(w, sym_entry.st_info);
        emit_byte(w, sym_entry.st_other);
        emit_u16le(w, sym_entry.st_shndx);
        emit_u64le(w, sym_entry.st_value);
        emit_u64le(w, sym_entry.st_size);
        
        local_count++;
    }
    
    // Write global symbols after locals
    for (int i = 0; i < p->symbol_count; i++) {
        Symbol* sym = &p->symbols[i];
        if (!sym->is_global) continue;  // Only globals now
        
        Elf64_Sym sym_entry;
        memset(&sym_entry, 0, sizeof(sym_entry));
        
        sym_entry.st_name = sym->strtab_offset;
        sym_entry.st_other = 0;
        sym_entry.st_size = 0;
        
        if (sym->is_extern) {
            sym_entry.st_shndx = SHN_UNDEF;
            sym_entry.st_info = ELF64_ST_INFO(STB_GLOBAL, STT_NOTYPE);
            sym_entry.st_value = 0;
        } else {
            sym_entry.st_shndx = 1;  // .text section
            sym_entry.st_value = sym->offset >= 0 ? sym->offset : 0;
            sym_entry.st_info = ELF64_ST_INFO(STB_GLOBAL, STT_FUNC);
        }
        
        emit_u32le(w, sym_entry.st_name);
        emit_byte(w, sym_entry.st_info);
        emit_byte(w, sym_entry.st_other);
        emit_u16le(w, sym_entry.st_shndx);
        emit_u64le(w, sym_entry.st_value);
        emit_u64le(w, sym_entry.st_size);
    }
    
    // Write .shstrtab section
    w->offset = shstrtab_offset;
    emit_bytes(w, (uint8_t*)shstrtab_data, shstrtab_size);
    
    // Write Section Headers
    w->offset = shdr_offset;
    
    // Null section header
    Elf64_Shdr null_shdr;
    memset(&null_shdr, 0, sizeof(null_shdr));
    for (int i = 0; i < sizeof(Elf64_Shdr); i++) {
        emit_byte(w, 0);
    }
    
    // .text section header
    Elf64_Shdr text_shdr;
    memset(&text_shdr, 0, sizeof(text_shdr));
    text_shdr.sh_name = 1;
    text_shdr.sh_type = SHT_PROGBITS;
    text_shdr.sh_flags = SHF_ALLOC | SHF_EXECINSTR;
    text_shdr.sh_addr = 0;
    text_shdr.sh_offset = text_offset;
    text_shdr.sh_size = p->text_size;
    text_shdr.sh_link = 0;
    text_shdr.sh_info = 0;
    text_shdr.sh_addralign = 1;
    text_shdr.sh_entsize = 0;
    
    emit_u32le(w, text_shdr.sh_name);
    emit_u32le(w, text_shdr.sh_type);
    emit_u64le(w, text_shdr.sh_flags);
    emit_u64le(w, text_shdr.sh_addr);
    emit_u64le(w, text_shdr.sh_offset);
    emit_u64le(w, text_shdr.sh_size);
    emit_u32le(w, text_shdr.sh_link);
    emit_u32le(w, text_shdr.sh_info);
    emit_u64le(w, text_shdr.sh_addralign);
    emit_u64le(w, text_shdr.sh_entsize);
    
    // .strtab section header
    Elf64_Shdr strtab_shdr;
    memset(&strtab_shdr, 0, sizeof(strtab_shdr));
    strtab_shdr.sh_name = 7;
    strtab_shdr.sh_type = SHT_STRTAB;
    strtab_shdr.sh_flags = 0;
    strtab_shdr.sh_addr = 0;
    strtab_shdr.sh_offset = strtab_offset;
    strtab_shdr.sh_size = strtab_size;
    strtab_shdr.sh_link = 0;
    strtab_shdr.sh_info = 0;
    strtab_shdr.sh_addralign = 1;
    strtab_shdr.sh_entsize = 0;
    
    emit_u32le(w, strtab_shdr.sh_name);
    emit_u32le(w, strtab_shdr.sh_type);
    emit_u64le(w, strtab_shdr.sh_flags);
    emit_u64le(w, strtab_shdr.sh_addr);
    emit_u64le(w, strtab_shdr.sh_offset);
    emit_u64le(w, strtab_shdr.sh_size);
    emit_u32le(w, strtab_shdr.sh_link);
    emit_u32le(w, strtab_shdr.sh_info);
    emit_u64le(w, strtab_shdr.sh_addralign);
    emit_u64le(w, strtab_shdr.sh_entsize);
    
    // .symtab section header
    // sh_info is already calculated during symbol writing (see above)
    Elf64_Shdr symtab_shdr;
    memset(&symtab_shdr, 0, sizeof(symtab_shdr));
    symtab_shdr.sh_name = 15;
    symtab_shdr.sh_type = SHT_SYMTAB;
    symtab_shdr.sh_flags = 0;
    symtab_shdr.sh_addr = 0;
    symtab_shdr.sh_offset = symtab_offset;
    symtab_shdr.sh_size = (p->symbol_count + 1) * sizeof(Elf64_Sym);
    symtab_shdr.sh_link = 2;
    symtab_shdr.sh_info = local_count;  // local_count from symbol writing loop
    symtab_shdr.sh_addralign = 8;
    symtab_shdr.sh_entsize = sizeof(Elf64_Sym);
    
    emit_u32le(w, symtab_shdr.sh_name);
    emit_u32le(w, symtab_shdr.sh_type);
    emit_u64le(w, symtab_shdr.sh_flags);
    emit_u64le(w, symtab_shdr.sh_addr);
    emit_u64le(w, symtab_shdr.sh_offset);
    emit_u64le(w, symtab_shdr.sh_size);
    emit_u32le(w, symtab_shdr.sh_link);
    emit_u32le(w, symtab_shdr.sh_info);
    emit_u64le(w, symtab_shdr.sh_addralign);
    emit_u64le(w, symtab_shdr.sh_entsize);
    
    // .shstrtab section header
    Elf64_Shdr shstrtab_shdr;
    memset(&shstrtab_shdr, 0, sizeof(shstrtab_shdr));
    shstrtab_shdr.sh_name = 23;
    shstrtab_shdr.sh_type = SHT_STRTAB;
    shstrtab_shdr.sh_flags = 0;
    shstrtab_shdr.sh_addr = 0;
    shstrtab_shdr.sh_offset = shstrtab_offset;
    shstrtab_shdr.sh_size = shstrtab_size;
    shstrtab_shdr.sh_link = 0;
    shstrtab_shdr.sh_info = 0;
    shstrtab_shdr.sh_addralign = 1;
    shstrtab_shdr.sh_entsize = 0;
    
    emit_u32le(w, shstrtab_shdr.sh_name);
    emit_u32le(w, shstrtab_shdr.sh_type);
    emit_u64le(w, shstrtab_shdr.sh_flags);
    emit_u64le(w, shstrtab_shdr.sh_addr);
    emit_u64le(w, shstrtab_shdr.sh_offset);
    emit_u64le(w, shstrtab_shdr.sh_size);
    emit_u32le(w, shstrtab_shdr.sh_link);
    emit_u32le(w, shstrtab_shdr.sh_info);
    emit_u64le(w, shstrtab_shdr.sh_addralign);
    emit_u64le(w, shstrtab_shdr.sh_entsize);
    
    free(strtab);
    
    fprintf(stderr, "[ELF WRITER] Wrote %d bytes\n", w->offset);
    return 1;
}
