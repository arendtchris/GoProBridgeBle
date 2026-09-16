#pragma once

#include <Arduino.h>
#include <functional>

class Esp32CamBridge;
class MSP;
class AppSettings;
class License;

class WebTerminal {
public:
  using StartCallback = std::function<void()>;

  void configure(Esp32CamBridge& bridge, MSP& msp, AppSettings& settings,
                 License& license, StartCallback startCallback);
  bool begin();
  void stop();
  void update();
  void handleUserCommand(const String& cmd);

  bool isRunning() const { return started; }
  IPAddress localIP() const;

  void print(const String& s);
  void println(const String& s);
  void printf(const char* fmt, ...);

private:
  void checkLicense(const String& cmd);
  void handleUserCommandLegacy(const String& cmd);

  Esp32CamBridge* bridge_ = nullptr;
  MSP* msp_ = nullptr;
  AppSettings* settings_ = nullptr;
  License* license_ = nullptr;
  StartCallback startCallback_;

  bool started = false;
  bool routesBound = false;
};

extern WebTerminal web;
