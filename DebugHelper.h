#pragma once

#include <stddef.h>
#include <stdint.h>

/**
 * Print formatted debug output on the current platform.
 *
 * Arduino builds write to Serial; native host builds write to stdout.
 */
void debugPrint(const char* format, ...);

/**
 * Print a byte buffer as space-separated hexadecimal values.
 */
void printHex(const uint8_t* data, size_t length);
