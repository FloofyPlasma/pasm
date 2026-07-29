CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -O2 -g
LDFLAGS =

SOURCES = main.c lexer.c parser.c encoder.c elf_writer.c
OBJECTS = $(SOURCES:.c=.o)
TARGET = stage0

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJECTS) $(LDFLAGS)

main.o: main.c lexer.h parser.h elf_writer.h
	$(CC) $(CFLAGS) -c main.c -o main.o

lexer.o: lexer.c lexer.h
	$(CC) $(CFLAGS) -c lexer.c -o lexer.o

parser.o: parser.c parser.h encoder.h lexer.h
	$(CC) $(CFLAGS) -c parser.c -o parser.o

encoder.o: encoder.c encoder.h
	$(CC) $(CFLAGS) -c encoder.c -o encoder.o

elf_writer.o: elf_writer.c elf_writer.h
	$(CC) $(CFLAGS) -c elf_writer.c -o elf_writer.o

test: all test.asm
	./stage0 < test.asm > out.bin && ./disasm.sh out.bin

clean:
	rm -f $(OBJECTS) $(TARGET)

.PHONY: all clean test exec
