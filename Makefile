# Portable host test build for GoProBridgeBle preset decoder (lightweight, no nanopb required for preset-parser).
#
# Usage:
#   make                      - build all host-test executables (does not run tests)
#   make build-preset-parser  - build full ProtoBuff + ID-parser test
#   make test-preset-parser   - build and run preset-parser test
#   make build-nanopb         - legacy nanopb stack (if sources present)
#   make test-nanopb          - build and run legacy nanopb test
#   make test                 - run available tests
#   make clean                - remove host-test build artifacts
#
# Windows (MSVC Developer PowerShell), preset-parser only:
#   cl /EHsc /W4 /std:c++17 /Isrc ^
#     UnitTests\PresetIdParserTest.cpp ^
#     src\MsgAssembler.cpp src\SerialDebug.cpp ^
#     src\ProtoBuff.cpp src\PresetIdParser.cpp ^
#     /link /OUT:PresetIdParserTest.exe
#   .\PresetIdParserTest.exe

PYTHON ?= python

BUILD_DIR := build/nanopb-test
GENERATED_DIR := src/protobuf/generated
NANOPB_DIR := nanopb

CPP_TEST := UnitTests/NanopbPresetTest.cpp
PRESET_PARSER_TEST := UnitTests/PresetIdParserTest.cpp

NANOPB_CPP_OBJECTS := \
	$(BUILD_DIR)/NanopbPresetTest.o \
	$(BUILD_DIR)/Camera.o \
	$(BUILD_DIR)/MsgAssembler.o \
	$(BUILD_DIR)/SerialDebug.o \
	$(BUILD_DIR)/PresetIdParser.o \
	$(BUILD_DIR)/ProtoBuff.o

PRESET_PARSER_CPP_OBJECTS := \
	$(BUILD_DIR)/PresetIdParserTest.o \
	$(BUILD_DIR)/MsgAssembler.o \
	$(BUILD_DIR)/SerialDebug.o \
	$(BUILD_DIR)/PresetIdParser.o \
	$(BUILD_DIR)/ProtoBuff.o

C_OBJECTS := \
	$(BUILD_DIR)/preset_status.pb.o \
	$(BUILD_DIR)/response_generic.pb.o \
	$(BUILD_DIR)/pb_common.o \
	$(BUILD_DIR)/pb_decode.o \
	$(BUILD_DIR)/pb_encode.o

NANOPB_OBJECTS := $(NANOPB_CPP_OBJECTS) $(C_OBJECTS)

ifeq ($(OS),Windows_NT)
    EXE := $(BUILD_DIR)/NanopbPresetTest.exe
    PRESET_PARSER_EXE := $(BUILD_DIR)/PresetIdParserTest.exe
    CXX ?= cl
    CC ?= cl
    MSVC := 1
else
    EXE := $(BUILD_DIR)/NanopbPresetTest
    PRESET_PARSER_EXE := $(BUILD_DIR)/PresetIdParserTest
    CXX ?= $(shell command -v clang++ 2>/dev/null || command -v g++)
    CC ?= $(shell command -v clang 2>/dev/null || command -v gcc)
endif

UNIX_INCLUDES := -Isrc -Isrc/protobuf/generated -Inanopb
MSVC_INCLUDES := /Isrc /Isrc/protobuf/generated /Inanopb

# Preset-parser test only needs /Isrc (no nanopb)
UNIX_PRESET_INCLUDES := -Isrc
MSVC_PRESET_INCLUDES := /Isrc

ifdef MSVC
    CXXFLAGS := /nologo /EHsc /W4 /std:c++17 $(MSVC_INCLUDES)
    CXXFLAGS_PRESET := /nologo /EHsc /W4 /std:c++17 $(MSVC_PRESET_INCLUDES)
    CFLAGS := /nologo /W4 $(MSVC_INCLUDES)
    LDFLAGS := /link /OUT:$(EXE)
    PRESET_PARSER_LDFLAGS := /link /OUT:$(PRESET_PARSER_EXE)
else
    CXXFLAGS := -std=c++17 -Wall -Wextra $(UNIX_INCLUDES)
    CXXFLAGS_PRESET := -std=c++17 -Wall -Wextra $(UNIX_PRESET_INCLUDES)
    CFLAGS := -Wall -Wextra $(UNIX_INCLUDES)
    LDFLAGS := -o $(EXE)
    PRESET_PARSER_LDFLAGS := -o $(PRESET_PARSER_EXE)
endif

.PHONY: all generate build-tests build-nanopb build-preset-parser test test-nanopb test-preset-parser clean

all: build-tests

build-tests: build-preset-parser

build-nanopb: $(EXE)
build-preset-parser: $(PRESET_PARSER_EXE)

generate:
	$(PYTHON) tools/generate_nanopb.py

$(BUILD_DIR):
	$(PYTHON) -c "from pathlib import Path; Path('$(BUILD_DIR)').mkdir(parents=True, exist_ok=True)"

ifdef MSVC
$(BUILD_DIR)/NanopbPresetTest.o: $(CPP_TEST) | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) /c $< /Fo$@

$(BUILD_DIR)/PresetIdParserTest.o: $(PRESET_PARSER_TEST) | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS_PRESET) /c $< /Fo$@

$(BUILD_DIR)/Camera.o: src/Camera.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) /c $< /Fo$@

$(BUILD_DIR)/MsgAssembler.o: src/MsgAssembler.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS_PRESET) /c $< /Fo$@

$(BUILD_DIR)/SerialDebug.o: src/SerialDebug.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS_PRESET) /c $< /Fo$@

$(BUILD_DIR)/PresetIdParser.o: src/PresetIdParser.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS_PRESET) /c $< /Fo$@

$(BUILD_DIR)/ProtoBuff.o: src/ProtoBuff.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS_PRESET) /c $< /Fo$@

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

$(EXE): generate $(NANOPB_OBJECTS)
	$(CXX) $(NANOPB_OBJECTS) $(LDFLAGS)

$(PRESET_PARSER_EXE): $(PRESET_PARSER_CPP_OBJECTS)
	$(CXX) $(PRESET_PARSER_CPP_OBJECTS) $(PRESET_PARSER_LDFLAGS)
else
$(BUILD_DIR)/NanopbPresetTest.o: $(CPP_TEST) | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/PresetIdParserTest.o: $(PRESET_PARSER_TEST) | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS_PRESET) -c $< -o $@

$(BUILD_DIR)/Camera.o: src/Camera.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/MsgAssembler.o: src/MsgAssembler.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS_PRESET) -c $< -o $@

$(BUILD_DIR)/SerialDebug.o: src/SerialDebug.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS_PRESET) -c $< -o $@

$(BUILD_DIR)/PresetIdParser.o: src/PresetIdParser.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS_PRESET) -c $< -o $@

$(BUILD_DIR)/ProtoBuff.o: src/ProtoBuff.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS_PRESET) -c $< -o $@

$(BUILD_DIR)/%.pb.o: $(GENERATED_DIR)/%.pb.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/pb_common.o: $(NANOPB_DIR)/pb_common.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/pb_decode.o: $(NANOPB_DIR)/pb_decode.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/pb_encode.o: $(NANOPB_DIR)/pb_encode.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(EXE): generate $(NANOPB_OBJECTS)
	$(CXX) $(NANOPB_OBJECTS) $(LDFLAGS)

$(PRESET_PARSER_EXE): $(PRESET_PARSER_CPP_OBJECTS)
	$(CXX) $(PRESET_PARSER_CPP_OBJECTS) $(PRESET_PARSER_LDFLAGS)
endif

test-nanopb: $(EXE)
	$(EXE)

test-preset-parser: $(PRESET_PARSER_EXE)
	$(PRESET_PARSER_EXE)

test: test-preset-parser

clean:
	$(PYTHON) -c "import shutil; shutil.rmtree('$(BUILD_DIR)', ignore_errors=True)"
