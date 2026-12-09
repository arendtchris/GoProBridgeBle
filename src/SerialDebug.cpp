#include "SerialDebug.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>

#if defined(ARDUINO)
#include <Arduino.h>
#endif

// SerialDebug is also a source-level macro in SerialDebug.h. Undefine it here
// so the real global reference can still be defined for ABI compatibility.
#undef SerialDebug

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

namespace {

struct ClassNameSpan {
    const char* begin;
    size_t length;
};

// Extrahiert den Klassen- oder Funktionsnamen aus der Compiler-Signatur.
ClassNameSpan getClassName(const char* function)
{
    if (!function)
        return {"Unknown", 7};

    // Find the opening parenthesis of the function signature. Everything
    // before it is the function name/signature we are interested in.
    const char* end = std::strchr(function, '(');
    if (!end)
        end = function + std::strlen(function);

    // Find the last scope operator before the argument list. That separates
    // the class from the member function.
    const char* methodScope = nullptr;
    for (const char* p = function; p + 1 < end; ++p) {
        if (p[0] == ':' && p[1] == ':')
            methodScope = p;
    }

    // Global/free function: use only the function name.
    if (!methodScope) {
        const char* functionBegin = function;
        for (const char* p = function; p < end; ++p) {
            if (*p == ' ' || *p == '\t')
                functionBegin = p + 1;
        }
        return {functionBegin, static_cast<size_t>(end - functionBegin)};
    }

    // If namespaces or nested classes are present, use the innermost class
    // name immediately before the member function.
    const char* classBegin = function;
    const char* previousScope = nullptr;
    for (const char* p = function; p + 1 < methodScope; ++p) {
        if (p[0] == ':' && p[1] == ':')
            previousScope = p;
    }

    if (previousScope) {
        classBegin = previousScope + 2;
    } else {
        // GCC/Clang: "void Camera::foo(...)"
        // MSVC:     "void __cdecl Camera::foo(...)"
        for (const char* p = function; p < methodScope; ++p) {
            if (*p == ' ' || *p == '\t')
                classBegin = p + 1;
        }
    }

    return {classBegin, static_cast<size_t>(methodScope - classBegin)};
}

// Gibt Klassenname und Quellzeile als Präfix für eine Debug-Ausgabe aus.
void printSourcePrefix(const char* function, int line)
{
    const ClassNameSpan className = getClassName(function);

#if defined(ARDUINO)
    Serial.print(" ");
    for (size_t i = 0; i < className.length; ++i)
        Serial.print(className.begin[i]);
    Serial.print("::[");
    Serial.print(line);
    Serial.print("] ");
#else
    std::printf(" ");
    std::printf("%.*s::[%d] ", static_cast<int>(className.length), className.begin, line);
#endif
}

} // namespace

void SerialDebugProxy::printf(const char* format, ...)
{
    if (!debug_.isDebug() || !format)
        return;

    printSourcePrefix(function_, line_);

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

void SerialDebugProxy::printHex(const uint8_t* data, size_t length)
{
    if (!debug_.isDebug())
        return;

    printSourcePrefix(function_, line_);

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
