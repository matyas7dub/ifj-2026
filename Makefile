CC     = gcc
CFLAGS = -Wall -Wextra -std=gnu11

SOURCES = $(wildcard src/*.c)
TARGET  = ifj-compiler

BUILD_DIR   = tests/build
DRIVER_SRCS = $(wildcard tests/drivers/*_driver.c)
DRIVERS     = $(patsubst tests/drivers/%.c,$(BUILD_DIR)/%,$(DRIVER_SRCS))

.PHONY: debug format clean test drivers

$(TARGET): main.c $(SOURCES)
	$(CC) $(CFLAGS) main.c $(SOURCES) -o $(TARGET)
	mkdir -p $(BUILD_DIR)
	cp $(TARGET) $(BUILD_DIR)/$(TARGET)

drivers: $(TARGET) $(DRIVERS)
$(BUILD_DIR)/%: tests/drivers/%.c $(SOURCES)
	$(CC) $(CFLAGS) -I src $< $(SOURCES) -o $@

debug: main.c $(SOURCES)
	$(CC) $(CFLAGS) -g -D DEBUG main.c $(SOURCES) -o $(TARGET)

format:
	clang-format -i main.c $(SOURCES) $(wildcard src/*.h) $(DRIVER_SRCS)

clean:
	rm -rf $(TARGET) .cache compile_commands.json
	$(MAKE) -C tests clean

test: drivers
	$(MAKE) -C tests
