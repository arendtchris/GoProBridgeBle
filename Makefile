# Portable host test build for the GoProBridgeBle nanopb preset decoder.
#
# Usage:
#   make generate   - regenerate nanopb sources
#   make test       - generate, build and run the host test
#   make clean      - remove host-test build artifacts
#
# The Makefile selects MSVC on Windows when cl.exe is available and GCC/Clang
# on Unix-like systems. The generated protobuf sources are treated as C.

PYTHON ?= python

ROOT := .
BUILD_DIR := build/nanopb-test
GENERATED_DIR := src/protobuf/generated
NANOPB_DIR := nanopb

CPP_TEST := UnitTests/NanopbPresetTest.cpp
CPP_SOURCES := src/MsgAssembler.cpp src/SerialDebug.cpp
C_SOURCES := \
	$(GENERATED_DIR)/preset_status.pb.c \
	$(GENERATED_DIR)/response_generic.pb.c \
	$(NANOPB_DIR)/pb_common.c \
	$(NANOPB_DIR)/pb_decode.c \
	$(NANOPB_DIR)/pb_encode.c

CPP_OBJECTS := $(BUILD_DIR)/NanopbPresetTest.o $(BUILD_DIR)/MsgAssembler.o $(BUILD_DIR)/SerialDebug.o
C_OBJECTS := \
	$(BUILD_DIR)/preset_status.pb.o \
	$(BUILD_DIR)/response_generic.pb.o \
	$(BUILD_DIR)/pb_common.o \
	$(BUILD_DIR)/pb_decode.o \
	$(BUILD_DIR)/pb_encode.o

OBJECTS := $(CPP_OBJECTS) $(C_OBJECTS)

ifeq ($(OS),Windows_NT)
    EXE := $(BUILD_DIR)/NanopbPresetTest.exe
    # Prefer MSVC when cl.exe is available. GNU Make on Windows normally has
    # either where.exe or a POSIX shell available, so use where for detection.
    ifneq ($(shell where cl 2>NUL),)
        CXX := cl
        CC := cl
        MSVC := 1
    else
        CXX ?= g++
        CC ?= gcc
    endif
else
    EXE := $(BUILD_DIR)/NanopbPresetTest
    CXX ?= $(shell command -v clang++ 2>/dev/null || command -v g++)
    CC ?= $(shell command -v clang 2>/dev/null || command -v gcc)
endif

COMMON_INCLUDES := -Isrc -Isrc/protobuf/generated -Inanopb

ifdef MSVC
    CXXFLAGS := /nologo /EHsc /W4 $(COMMON_INCLUDES:/=-I)
    CFLAGS := /nologo /W4 $(COMMON_INCLUDES:/=-I)
    LDFLAGS := /link /OUT:$(EXE)
else
    CXXFLAGS := -std=c++17 -Wall -Wextra $(COMMON_INCLUDES)
    CFLAGS := -Wall -Wextra $(COMMON_INCLUDES)
    LDFLAGS := -o $(EXE)
endif

.PHONY: all generate test clean

all: test

generate:
	$(PYTHON) tools/generate_nanopb.py

$(BUILD_DIR):
	$(PYTHON) -c "from pathlib import Path; Path('$(BUILD_DIR)').mkdir(parents=True, exist_ok=True)"

ifdef MSVC
$(BUILD_DIR)/NanopbPresetTest.o: $(CPP_TEST) | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) /c $< /Fo$@

$(BUILD_DIR)/MsgAssembler.o: src/MsgAssembler.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) /c $< /Fo$@

$(BUILD_DIR)/SerialDebug.o: src/SerialDebug.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) /c $< /Fo$@

$(BUILD_DIR)/preset_status.pb.o: $(GENERATED_DIR)/preset_status.pb.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) /c $< /Fo$@

$(BUILD_DIR)/response_generic.pb.o: $(GENERATED_DIR)/response_generic.pb.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) /c $< /Fo$@

$(BUILD_DIR)/pb_common.o: $(NANOPB_DIR)/pb_common.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) /c $< /Fo$@

$(BUILD_DIR)/pb_decode.o: $(NANOPB_DIR)/pb_decode.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) /c $< /Fo$@

$(BUILD_DIR)/pb_encode.o: $(NANOPB_DIR)/pb_encode.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) /c $< /Fo$@

$(EXE): $(OBJECTS)
	$(CXX) $(OBJECTS) $(LDFLAGS)
else
$(BUILD_DIR)/%.o: UnitTests/%.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/MsgAssembler.o: src/MsgAssembler.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/SerialDebug.o: src/SerialDebug.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/%.pb.o: $(GENERATED_DIR)/%.pb.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/pb_common.o: $(NANOPB_DIR)/pb_common.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/pb_decode.o: $(NANOPB_DIR)/pb_decode.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/pb_encode.o: $(NANOPB_DIR)/pb_encode.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(EXE): $(OBJECTS)
	$(CXX) $(OBJECTS) $(LDFLAGS)
endif

test: generate $(EXE)
	$(EXE)

clean:
	$(PYTHON) -c "import shutil; shutil.rmtree('$(BUILD_DIR)', ignore_errors=True)"
