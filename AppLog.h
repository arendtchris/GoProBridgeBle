#pragma once
#include <Arduino.h>

class WebTerminal;

/** Serial immer; optional parallel ins Web-Terminal (BLE-Config-Befehle). */
namespace AppLog {
  void setWeb(WebTerminal* w);
  void setMirrorWeb(bool on);   // true während Web-Befehl
  bool mirrorWeb();

  void print(const String& s);
  void println(const String& s);
  void printf(const char* fmt, ...);
}
