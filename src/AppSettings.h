#pragma once

#include <Arduino.h>
#include <Preferences.h>
#include "config.h"

/**
 * AppSettings – abgesicherte / persistente Werte in NVS (Preferences)
 *
 * Namespace: "goprobridge"
 * Keys: rc_ch, lic_hash, um0..um3, up1..up3, fc_link, …
 */
class AppSettings {
public:
  AppSettings() = default;

  /** NVS öffnen (einmal in setup). */
  bool begin();

  // ---- USER mode range overrides ----
  bool getUserModeOverride(uint8_t userIndex, uint8_t& auxChannel,
                           uint8_t& startStep, uint8_t& endStep) const;
  void setUserModeOverride(uint8_t userIndex, uint8_t auxChannel,
                           uint8_t startStep, uint8_t endStep);
  void clearUserModeOverride(uint8_t userIndex);

  // ---- USER2..USER4 → GoPro preset slot ----
  static constexpr uint8_t PRESET_SLOT_DISABLED = 0xFF;
  uint8_t getUserPresetSlot(uint8_t userIndex) const;
  void setUserPresetSlot(uint8_t userIndex, uint8_t presetIndex);
  void clearUserPresetSlot(uint8_t userIndex);

  // ---- FC link mode (0=Betaflight, 1=KISS passthrough) ----
  uint8_t getFcLinkMode() const;
  void setFcLinkMode(uint8_t mode);
  bool isKissPassthrough() const { return getFcLinkMode() == FC_LINK_KISS_PASSTHROUGH; }

  // ---- Lizenz-Hash (SHA256 hex) ----
  String getLicenseHash() const;
  void setLicenseHash(const String& hash);
  void clearLicenseHash();

private:
  static constexpr const char* NS = "goprobridge";
  static constexpr const char* KEY_RC_CH = "rc_ch";
  static constexpr const char* KEY_LIC   = "lic_hash";
  static constexpr const char* KEY_FC_LINK = "fc_link";

  Preferences prefs_;
  bool ready_ = false;
  bool openRead();
  bool openWrite();
  void close();
};
