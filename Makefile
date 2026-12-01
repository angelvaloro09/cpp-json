CXX ?= g++
AR ?= ar
PYTHON ?= python
CXXFLAGS ?= -std=c++17 -Wall -Wextra -Wpedantic -O2
CPPFLAGS := -Iinclude

ifeq ($(OS),Windows_NT)
	EXE_EXT := .exe
else
	EXE_EXT :=
endif

BUILD_DIR := build
OBJ_DIR := $(BUILD_DIR)/obj
LIB_TARGET := $(BUILD_DIR)/libjson.a
TEST_TARGET := $(BUILD_DIR)/test_json$(EXE_EXT)
CONF_TARGET := $(BUILD_DIR)/test_conformance$(EXE_EXT)
AMALGAM_TEST_TARGET := $(BUILD_DIR)/test_amalgamated$(EXE_EXT)
BENCH_TARGET := $(BUILD_DIR)/bench_json$(EXE_EXT)

SRCS := \
	src/JsonEncoding.cpp \
	src/JsonValue.cpp \
	src/JsonParser.cpp \
	src/JsonWriter.cpp \
	src/JsonSerializer.cpp

OBJS := $(patsubst src/%.cpp,$(OBJ_DIR)/%.o,$(SRCS))

EXAMPLE_SRCS := \
	examples/basic.cpp \
	examples/class_mapping.cpp \
	examples/streaming_writer.cpp

EXAMPLE_BINS := $(patsubst examples/%.cpp,$(BUILD_DIR)/examples/%$(EXE_EXT),$(EXAMPLE_SRCS))

.PHONY: all test examples bench amalgamate test-amalgamated clean

all: $(LIB_TARGET)

$(LIB_TARGET): $(OBJS)
	@mkdir -p $(dir $@)
	$(AR) rcs $@ $^

$(OBJ_DIR)/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

$(TEST_TARGET): tests/test_json.cpp $(LIB_TARGET)
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(LIB_TARGET) -o $@

$(CONF_TARGET): tests/test_conformance.cpp $(LIB_TARGET)
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(LIB_TARGET) -o $@

$(BUILD_DIR)/examples/%$(EXE_EXT): examples/%.cpp $(LIB_TARGET)
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(LIB_TARGET) -o $@

$(BENCH_TARGET): benchmarks/bench_json.cpp $(LIB_TARGET)
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(LIB_TARGET) -o $@

test: $(TEST_TARGET) $(CONF_TARGET)
	./$(TEST_TARGET)
	./$(CONF_TARGET)

examples: $(EXAMPLE_BINS)

bench: $(BENCH_TARGET)
	./$(BENCH_TARGET)

amalgamate:
	$(PYTHON) scripts/amalgamate.py

$(AMALGAM_TEST_TARGET): tests/test_json.cpp single_include/json.hpp single_include/json.cpp
	@mkdir -p $(dir $@)
	$(CXX) -Isingle_include -DCPP_JSON_AMALGAMATED $(CXXFLAGS) tests/test_json.cpp single_include/json.cpp -o $@

test-amalgamated: amalgamate $(AMALGAM_TEST_TARGET)
	./$(AMALGAM_TEST_TARGET)

clean:
	rm -rf $(BUILD_DIR)
