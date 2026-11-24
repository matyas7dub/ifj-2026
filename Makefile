CC     = gcc
CFLAGS = -Wall -Wextra -std=gnu11
FORMAT = clang-format

SOURCES = main.c scanner.c scanner.h input.c input.h error.c error.h parser.c parser.h stack.c stack.h expression.c expression.h bvs.c bvs.h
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
