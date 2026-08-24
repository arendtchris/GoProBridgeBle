#pragma once

#include <Arduino.h>
#include <functional>

/**
 * WebTerminal – WiFi SoftAP + WebSocket-Terminal
 *
 * Nur für BLE-Konfiguration (Bonds, Scan, Connect, …).
 * Bei Drone Armed (MSP_STATUS) wird stop() aufgerufen → WiFi aus.
 * Disarmed → begin() startet SoftAP erneut.
 *
 * Browser: http://192.168.4.1/  (WebSocket /ws)
 */
class WebTerminal {
public:
  using MessageCallback = std::function<void(const String&)>;

  // ---- Lifecycle ----
  bool begin();              // SoftAP + HTTP/WS starten
  void stop();               // Server + WiFi aus (z. B. Armed)
  void update();             // cleanupClients, in loop() aufrufen

  // ---- Callback ----
  void onMessage(MessageCallback cb);

  // ---- Status ----
  bool isRunning() const { return started; }
  IPAddress localIP() const;

  // ---- Ausgabe an alle WS-Clients ----
  void print(const String& s);
  void println(const String& s);
  void printf(const char* fmt, ...);

private:
  MessageCallback messageCb;
  bool started     = false;  // SoftAP/Server aktiv
  bool routesBound = false;  // HTTP-Routen einmalig registriert
};
