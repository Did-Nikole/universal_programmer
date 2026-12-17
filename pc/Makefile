CXX      := g++
CXXFLAGS := -std=c++20 -Wall -Wextra -Wpedantic -O2 -Isrc -MMD -MP
LDFLAGS  :=

BUILD_DIR := build
OBJ_DIR   := $(BUILD_DIR)/obj

LIB_SRCS := \
	src/crc32.cpp \
	src/tar.cpp \
	src/elf.cpp \
	src/manifest.cpp \
	src/upkg.cpp \
	src/report.cpp

LIB_OBJS  := $(patsubst src/%.cpp,$(OBJ_DIR)/%.o,$(LIB_SRCS))
MAIN_OBJ  := $(OBJ_DIR)/main.o
TEST_OBJ  := $(OBJ_DIR)/test_main.o

TARGET      := $(BUILD_DIR)/universal_programmer
TEST_TARGET := $(BUILD_DIR)/test_universal_programmer

DEPS := $(LIB_OBJS:.o=.d) $(MAIN_OBJ:.o=.d) $(TEST_OBJ:.o=.d)

.PHONY: all build test clean

all: build

build: $(TARGET)

$(TARGET): $(LIB_OBJS) $(MAIN_OBJ)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS)

$(TEST_TARGET): $(LIB_OBJS) $(TEST_OBJ)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS)

$(OBJ_DIR)/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(OBJ_DIR)/test_main.o: tests/test_main.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

test: $(TEST_TARGET)
	./$(TEST_TARGET)

clean:
	rm -rf $(BUILD_DIR)

-include $(DEPS)
