CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -O2 -g
LDFLAGS =

SOURCES = main.c lexer.c parser.c
OBJECTS = $(SOURCES:.c=.o)
TARGET = stage0

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJECTS) $(LDFLAGS)

main.o: main.c lexer.h parser.h
	$(CC) $(CFLAGS) -c main.c -o main.o

lexer.o: lexer.c lexer.h
	$(CC) $(CFLAGS) -c lexer.c -o lexer.o

parser.o: parser.c parser.h
	$(CC) $(CFLAGS) -c parser.c -o parser.o

clean:
	rm -f $(OBJECTS) $(TARGET)

.PHONY: all clean
