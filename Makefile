CC ?= gcc

CFLAGS_COMMON := -std=c17 -Wall -Wextra -Werror -pedantic -Iinclude
CFLAGS_RELEASE := $(CFLAGS_COMMON) -O2
CFLAGS_DEBUG := $(CFLAGS_COMMON) -g -O0 -fsanitize=address,undefined -fno-omit-frame-pointer
LDFLAGS_DEBUG := -fsanitize=address,undefined

BUILD_DIR := build
OBJ_REL_DIR := $(BUILD_DIR)/obj/release
OBJ_DBG_DIR := $(BUILD_DIR)/obj/debug

LIB_SRCS := src/dfa.c src/parser.c src/trace.c src/cli.c
MAIN_SRC := src/main.c
TEST_SRC := tests/test_runner.c
HEADERS := include/dfa.h include/parser.h include/trace.h include/cli.h

LIB_OBJS_REL := $(patsubst src/%.c,$(OBJ_REL_DIR)/%.o,$(LIB_SRCS))
MAIN_OBJ_REL := $(OBJ_REL_DIR)/main.o

LIB_OBJS_DBG := $(patsubst src/%.c,$(OBJ_DBG_DIR)/%.o,$(LIB_SRCS))
MAIN_OBJ_DBG := $(OBJ_DBG_DIR)/main.o
TEST_OBJ_DBG := $(OBJ_DBG_DIR)/test_runner.o

TARGET_REL := $(BUILD_DIR)/dfa-trace
TARGET_DBG := $(BUILD_DIR)/dfa-trace-debug
TARGET_TEST := $(BUILD_DIR)/test_runner

.PHONY: all debug test clean

all: $(TARGET_REL)

debug: $(TARGET_DBG)

$(TARGET_REL): $(LIB_OBJS_REL) $(MAIN_OBJ_REL)
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS_RELEASE) -o $@ $^

$(TARGET_DBG): $(LIB_OBJS_DBG) $(MAIN_OBJ_DBG)
	@mkdir -p $(BUILD_DIR)
	$(CC) $(LDFLAGS_DEBUG) -o $@ $^

$(TARGET_TEST): $(LIB_OBJS_DBG) $(TEST_OBJ_DBG)
	@mkdir -p $(BUILD_DIR)
	$(CC) $(LDFLAGS_DEBUG) -o $@ $^

$(OBJ_REL_DIR)/%.o: src/%.c $(HEADERS)
	@mkdir -p $(OBJ_REL_DIR)
	$(CC) $(CFLAGS_RELEASE) -c $< -o $@

$(OBJ_DBG_DIR)/%.o: src/%.c $(HEADERS)
	@mkdir -p $(OBJ_DBG_DIR)
	$(CC) $(CFLAGS_DEBUG) -c $< -o $@

$(OBJ_DBG_DIR)/test_runner.o: $(TEST_SRC) $(HEADERS)
	@mkdir -p $(OBJ_DBG_DIR)
	$(CC) $(CFLAGS_DEBUG) -c $< -o $@

test: $(TARGET_TEST) $(TARGET_DBG)
	./$(TARGET_TEST)
	sh tests/test_cli.sh ./$(TARGET_DBG)

clean:
	rm -rf $(BUILD_DIR)
