#pragma once

#include <Arduino.h>

class WebTerminal;

/**
 * AppLog – einheitliche Log-Ausgabe
 *
 * Immer USB-Serial. Wenn WebTerminal läuft, parallel ins Browser-Terminal.
 */
namespace AppLog {

  void setWeb(WebTerminal* w);

  void print(const String& s);
  void println(const String& s);
  void printf(const char* fmt, ...);

}  // namespace AppLog
