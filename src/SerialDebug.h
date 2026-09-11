#pragma once

#include <stddef.h>
#include <stdint.h>

class SerialDebugClass {
public:
    static SerialDebugClass& instance();

    void setDebug(bool enabled);
    bool isDebug() const;

    void printf(const char* format, ...);
    void printHex(const uint8_t* data, size_t length);

private:
    SerialDebugClass() = default;

    bool debugEnabled_ = false;
};

extern SerialDebugClass& SerialDebug;
