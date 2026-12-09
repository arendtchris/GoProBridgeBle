#pragma once

#include <Arduino.h>
#include <stdarg.h>
#include "WebTerminal.h"

// Compatibility shim during the WebTerminal logging migration.
namespace AppLog {
  // Leitet Text an das Web-Terminal weiter.
  inline void print(const String& s) { web.print(s); }
  // Leitet Text samt Zeilenumbruch an das Web-Terminal weiter.
  inline void println(const String& s) { web.println(s); }
  // Formatiert eine Nachricht in einem begrenzten Puffer und sendet sie ans Web-Terminal.
  inline void printf(const char* fmt, ...) {
    char buf[256];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    web.print(String(buf));
  }
}
