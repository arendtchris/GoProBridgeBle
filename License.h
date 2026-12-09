#pragma once

#include <Arduino.h>
#include "AppSettings.h"

/**
 * License – Factory-Whitelist (eFuse-MAC) + SHA256-Aktivierung
 * Persistenz über AppSettings:: (static)
 */
class License {
public:
  License() = default;

  void setSalt(const char* salt);
  bool isActive() const { return active_; }
  bool check();
  bool activate(const String& serverHash);
  void clear();

  String deviceId() const;
  String expectedHash() const;
  void printStatus() const;

private:
  const char* salt_ = "E1CB281809F6DA7FFE806FF164D7B1F2";
  bool active_ = false;

  static String sha256Hex(const String& input);
  bool isStoredLicensed() const;
};
