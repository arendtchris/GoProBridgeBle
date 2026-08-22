#pragma once

#include <Arduino.h>
#include <functional>

/**
 * WiFi SoftAP + schlanker Web-Terminal (ohne WebSerial)
 * ----------------------------------------------------
 * - SoftAP aus config.h
 * - Browser: http://192.168.4.1/
 * - WebSocket /ws für Terminal I/O
 * - Eingehende Zeilen → Message-Callback
 * - print/println → USB-Serial + alle WS-Clients
 */

class WebTerminal {
public:
  using MessageCallback = std::function<void(const String&)>;

  bool begin();
  void update();
  void onMessage(MessageCallback cb);

  void print(const String& s);
  void println(const String& s);
  void printf(const char* fmt, ...);

  IPAddress localIP() const;

private:
  MessageCallback messageCb;
  bool started = false;
};
