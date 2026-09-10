#pragma once
#include <stddef.h>
#include <stdint.h>
void debugPrint(const char* format, ...);
void printHex(const uint8_t* data, size_t length);
