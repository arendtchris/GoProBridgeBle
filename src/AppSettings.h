#pragma once

#include <Arduino.h>
#include <Preferences.h>
#include "config.h"

/**
 * AppSettings – abgesicherte / persistente Werte in NVS (Preferences)
 *
 * Namespace: "goprobridge"
 * Keys: rc_ch, lic_hash, …
 */
class AppSettings {
public:
  AppSettings() = default;

  /** NVS öffnen (einmal in setup). */
  bool begin();

  // ---- RC Shutter-Kanal (0-basiert) ----
  uint8_t getRcShutterChannel() const { return rcShutterChannel_; }
  void setRcShutterChannel(uint8_t ch);  // speichert sofort

  // ---- Lizenz-Hash (SHA256 hex) ----
  String getLicenseHash() const;
  void setLicenseHash(const String& hash);
  void clearLicenseHash();

private:
  static constexpr const char* NS = "goprobridge";
  static constexpr const char* KEY_RC_CH = "rc_ch";
  static constexpr const char* KEY_LIC   = "lic_hash";

  Preferences prefs_;
  bool ready_ = false;
  uint8_t rcShutterChannel_ = MSP_RC_SHUTTER_CH;

  bool openRead();
  bool openWrite();
  void close();
};
