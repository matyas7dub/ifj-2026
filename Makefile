CC     = gcc
CFLAGS = -Wall -Wextra -std=gnu11

SOURCES = $(wildcard src/*.c)
TARGET  = ifj-compiler

.PHONY: debug format clean test

$(TARGET): main.c $(SOURCES)
	$(CC) $(CFLAGS) main.c $(SOURCES) -o $(TARGET)

debug: main.c $(SOURCES)
	$(CC) $(CFLAGS) -g -D DEBUG main.c $(SOURCES) -o $(TARGET)

format:
	clang-format -i main.c $(SOURCES) $(wildcard src/*.h)

clean:
	rm -rf $(TARGET) $(BUILD_DIR) .cache compile_commands.json

test: drivers
	$(MAKE) -C test
