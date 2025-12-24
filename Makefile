# Makefile

CC = clang
CFLAGS = -Wall -Wextra -std=c11
LIBS = -lraylib -lGL -lm -lpthread -ldl -lrt -lX11 -lcurl

SRC = src/main.c
TARGET = target/main
BUILD_DIR = target

.PHONY: all clean run

all: prepare $(TARGET)

prepare:
	@mkdir -p $(BUILD_DIR)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) $(SRC) -o $(TARGET) $(LIBS)

clean:
	rm -rf $(BUILD_DIR)

run: all
	./$(TARGET)
