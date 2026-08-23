#pragma once

#include <Arduino.h>
#include <functional>

/**
 * WiFi SoftAP + Web-Terminal (nur BLE-Config)
 * Kann bei Armed (MSP) gestoppt und später neu gestartet werden.
 */

class WebTerminal {
public:
  using MessageCallback = std::function<void(const String&)>;

  bool begin();   // SoftAP + Server starten
  void stop();    // Server aus, WiFi aus (Armed)
  void update();
  void onMessage(MessageCallback cb);

  bool isRunning() const { return started; }

  void print(const String& s);
  void println(const String& s);
  void printf(const char* fmt, ...);

  IPAddress localIP() const;

private:
  MessageCallback messageCb;
  bool started = false;
  bool routesBound = false;
};
