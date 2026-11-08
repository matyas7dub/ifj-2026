CC     = gcc
CFLAGS = -Wall -Wextra
FORMAT = clang-format

SOURCES = main.c scanner.c scanner.h bvs.c bvs.h
TARGET  = ifj-compiler

.PHONY: format clean

build: $(SOURCES)
	$(CC) $(CFLAGS) $(SOURCES) -o $(TARGET)

format:
	$(FORMAT) -i $(SOURCES)

clean:
	rm -f $(TARGET)
