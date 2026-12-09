# Portable host test build for GoProBridgeBle preset parser.
#
# Usage:
#   make                      - build the preset-parser test (does not run it)
#   make test-preset-parser   - build and run preset-parser test
#   make test                 - build and run preset-parser test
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

BUILD_DIR := build/preset-parser-test
BLACKMAGIC_BUILD_DIR := build/blackmagic-test
BLACKMAGIC_TEST_EXE := $(BLACKMAGIC_BUILD_DIR)/BlackmagicTest
PRESET_PARSER_TEST := UnitTests/PresetIdParserTest.cpp

PRESET_PARSER_CPP_OBJECTS := \
	$(BUILD_DIR)/PresetIdParserTest.o \
	$(BUILD_DIR)/MsgAssembler.o \
	$(BUILD_DIR)/SerialDebug.o \
	$(BUILD_DIR)/PresetIdParser.o \
	$(BUILD_DIR)/ProtoBuff.o

ifeq ($(OS),Windows_NT)
    PRESET_PARSER_EXE := $(BUILD_DIR)/PresetIdParserTest.exe
    CXX ?= cl
    CC ?= cl
    MSVC := 1
else
    PRESET_PARSER_EXE := $(BUILD_DIR)/PresetIdParserTest
    CXX ?= $(shell command -v clang++ 2>/dev/null || command -v g++)
    CC ?= $(shell command -v clang 2>/dev/null || command -v gcc)
endif

UNIX_PRESET_INCLUDES := -Isrc
MSVC_PRESET_INCLUDES := /Isrc

ifdef MSVC
    CXXFLAGS_PRESET := /nologo /EHsc /W4 /std:c++17 $(MSVC_PRESET_INCLUDES)
    PRESET_PARSER_LDFLAGS := /link /OUT:$(PRESET_PARSER_EXE)
else
    CXXFLAGS_PRESET := -std=c++17 -Wall -Wextra $(UNIX_PRESET_INCLUDES)
    PRESET_PARSER_LDFLAGS := -o $(PRESET_PARSER_EXE)
endif

.PHONY: all build-preset-parser build-blackmagic test test-preset-parser test-blackmagic clean

all: build-preset-parser build-blackmagic
build-preset-parser: $(PRESET_PARSER_EXE)

$(BUILD_DIR):
	$(PYTHON) -c "from pathlib import Path; Path('$(BUILD_DIR)').mkdir(parents=True, exist_ok=True)"

ifdef MSVC
$(BUILD_DIR)/PresetIdParserTest.o: $(PRESET_PARSER_TEST) | $(BUILD_DIR)

$(BUILD_DIR)/MsgAssembler.o: src/MsgAssembler.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS_PRESET) /c $< /Fo$@

$(BUILD_DIR)/SerialDebug.o: src/SerialDebug.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS_PRESET) /c $< /Fo$@

$(BUILD_DIR)/PresetIdParser.o: src/PresetIdParser.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS_PRESET) /c $< /Fo$@

$(BUILD_DIR)/ProtoBuff.o: src/ProtoBuff.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS_PRESET) /c $< /Fo$@

$(PRESET_PARSER_EXE): $(PRESET_PARSER_CPP_OBJECTS)
	$(CXX) $(PRESET_PARSER_CPP_OBJECTS) $(PRESET_PARSER_LDFLAGS)
else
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

$(PRESET_PARSER_EXE): $(PRESET_PARSER_CPP_OBJECTS)
	$(CXX) $(PRESET_PARSER_CPP_OBJECTS) $(PRESET_PARSER_LDFLAGS)
endif

 
$(BLACKMAGIC_BUILD_DIR):
	$(PYTHON) -c "from pathlib import Path; Path('$(BLACKMAGIC_BUILD_DIR)').mkdir(parents=True, exist_ok=True)"

ifdef MSVC
$(BLACKMAGIC_TEST_EXE): UnitTests/BlackmagicTest.cpp src/Blackmagic.cpp src/Blackmagic.h src/ICamera.h | $(BLACKMAGIC_BUILD_DIR)
	$(CXX) $(CXXFLAGS_PRESET) UnitTests\\BlackmagicTest.cpp src\\Blackmagic.cpp /link /OUT:$@
else
$(BLACKMAGIC_TEST_EXE): UnitTests/BlackmagicTest.cpp src/Blackmagic.cpp src/Blackmagic.h src/ICamera.h | $(BLACKMAGIC_BUILD_DIR)
	$(CXX) $(CXXFLAGS_PRESET) UnitTests/BlackmagicTest.cpp src/Blackmagic.cpp -o $@
endif

build-blackmagic: $(BLACKMAGIC_TEST_EXE)

test-blackmagic: $(BLACKMAGIC_TEST_EXE)
	$(BLACKMAGIC_TEST_EXE)

test-preset-parser: $(PRESET_PARSER_EXE)
	$(PRESET_PARSER_EXE)

test: test-preset-parser test-blackmagic

clean:
	$(PYTHON) -c "import shutil; shutil.rmtree('$(BUILD_DIR)', ignore_errors=True); shutil.rmtree('$(BLACKMAGIC_BUILD_DIR)', ignore_errors=True)"
