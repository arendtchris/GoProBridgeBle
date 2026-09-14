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

// Proxy used by the SerialDebug macro below.  The macro captures the call
// site (__LINE__) and the compiler's function signature, so every debug
// message is automatically tagged like:
//
//   Camera::[123] message
//
// No individual call site has to be edited just to add source information.
class SerialDebugProxy {
public:
    SerialDebugProxy(SerialDebugClass& debug, const char* function, int line)
        : debug_(debug), function_(function), line_(line) {}

    void setDebug(bool enabled) { debug_.setDebug(enabled); }
    bool isDebug() const { return debug_.isDebug(); }

    void printf(const char* format, ...);
    void printHex(const uint8_t* data, size_t length);

private:
    SerialDebugClass& debug_;
    const char* function_;
    int line_;
};

// Keep the real symbol available for SerialDebug.cpp and external code, while
// all normal source-level uses automatically capture the caller's line.
extern SerialDebugClass& SerialDebug;

#if defined(_MSC_VER)
#define SERIAL_DEBUG_FUNCTION __FUNCSIG__
#elif defined(__GNUC__) || defined(__clang__)
#define SERIAL_DEBUG_FUNCTION __PRETTY_FUNCTION__
#else
#define SERIAL_DEBUG_FUNCTION __func__
#endif

#define SerialDebug SerialDebugProxy(SerialDebugClass::instance(), SERIAL_DEBUG_FUNCTION, __LINE__)
