#include "DebugHelper.h"

#include <cstdarg>
#include <cstdio>

#if defined(ARDUINO)
#include <Arduino.h>
#endif

SerialDebugClass& SerialDebugClass::instance()
{
    static SerialDebugClass instance;
    return instance;
}

SerialDebugClass& SerialDebug = SerialDebugClass::instance();

void SerialDebugClass::setDebug(bool enabled)
{
    debugEnabled_ = enabled;
}

bool SerialDebugClass::isDebug() const
{
    return debugEnabled_;
}

void SerialDebugClass::printf(const char* format, ...)
{
    if (!debugEnabled_ || !format)
        return;

    va_list args;
    va_start(args, format);

#if defined(ARDUINO)
    char buffer[256];
    vsnprintf(buffer, sizeof(buffer), format, args);
    Serial.print(buffer);
#else
    std::vprintf(format, args);
#endif

    va_end(args);
}

void SerialDebugClass::printHex(const uint8_t* data, size_t length)
{
    if (!debugEnabled_)
        return;

#if defined(ARDUINO)
    if (!data) {
        Serial.println("<null>");
        return;
    }

    for (size_t i = 0; i < length; ++i) {
        if (i > 0)
            Serial.print(" ");
        if (data[i] < 0x10)
            Serial.print("0");
        Serial.print(data[i], HEX);
    }

    Serial.println();
#else
    if (!data) {
        std::printf("<null>\n");
        return;
    }

    for (size_t i = 0; i < length; ++i) {
        std::printf("%02X", data[i]);
        if (i + 1 < length)
            std::printf(" ");
    }

    std::printf("\n");
#endif
}
