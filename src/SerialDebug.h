#pragma once

#include <stddef.h>
#include <stdint.h>

class SerialDebugClass {
public:
    // Liefert die globale Debug-Instanz.
    static SerialDebugClass& instance();

    // Aktiviert oder deaktiviert die Ausgabe.
    void setDebug(bool enabled);
    // Meldet, ob Debug-Ausgaben aktiviert sind.
    bool isDebug() const;

    // Formatiert eine Debug-Zeile und gibt sie über Serial aus.
    void printf(const char* format, ...);
    // Gibt einen Bytebereich als Hexadezimalwerte aus.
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
    // Bindet eine Debug-Ausgabe an Funktionsname und Quellzeile des Aufrufers.
    SerialDebugProxy(SerialDebugClass& debug, const char* function, int line)
        : debug_(debug), function_(function), line_(line) {}

    // Leitet die Aktivierung an die globale Debug-Instanz weiter.
    void setDebug(bool enabled) { debug_.setDebug(enabled); }
    // Fragt den Aktivierungszustand der globalen Debug-Instanz ab.
    bool isDebug() const { return debug_.isDebug(); }

    // Gibt eine formatierte, mit Aufruferinformationen versehene Debug-Zeile aus.
    void printf(const char* format, ...);
    // Gibt Bytes mit dem Funktions- und Zeilenpräfix des Aufrufers als Hex aus.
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
