#pragma once

#include <Arduino.h>

class WebTerminal;

/**
 * AppLog – einheitliche Log-Ausgabe
 *
 * Immer auf USB-Serial. Optional parallel ins Web-Terminal
 * (während BLE-Config-Befehlen aus dem Browser).
 */
namespace AppLog {

  // ---- Konfiguration ----
  void setWeb(WebTerminal* w);   // WebTerminal-Instanz setzen (setup)
  void setMirrorWeb(bool on);    // true = zusätzlich ins Web spiegeln
  bool mirrorWeb();

  // ---- Ausgabe ----
  void print(const String& s);
  void println(const String& s);
  void printf(const char* fmt, ...);

}  // namespace AppLog
