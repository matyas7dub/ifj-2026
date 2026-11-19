CC     = gcc
CFLAGS = -Wall -Wextra -std=gnu11
FORMAT = clang-format

SOURCES = main.c scanner.c input.c error.c parser.c stack.c expression.c bvs.c symtable.c semantic.c ir.c ir_generator.c codegen.c
TARGET  = ifj-compiler

.PHONY: format clean

build: $(SOURCES)
	$(CC) $(CFLAGS) $(SOURCES) -o $(TARGET)

debug: $(SOURCES)
	$(CC) $(CFLAGS) -g -D DEBUG $(SOURCES) -o $(TARGET)

format:
	$(FORMAT) -i $(SOURCES)

clean:
	rm -f $(TARGET)
