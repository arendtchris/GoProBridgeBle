#pragma once

#include <Arduino.h>
#include <Preferences.h>
#include "config.h"

/**
 * AppSettings – abgesicherte / persistente Werte in NVS (Preferences)
 *
 * Namespace: "goprobridge"
 * Keys: rc_ch, lic_hash, um0..um3, up1..up3 (USER2-4 preset slots), …
 */
class AppSettings {
public:
  AppSettings() = default;

  /** NVS öffnen (einmal in setup). */
  bool begin();

  // ---- RC Shutter-Kanal (0-basiert) ----
  uint8_t getRcShutterChannel() const { return rcShutterChannel_; }
  void setRcShutterChannel(uint8_t ch);  // speichert sofort

  // ---- USER mode range overrides ----
  // Returns true when a persistent terminal override exists.
  bool getUserModeOverride(uint8_t userIndex, uint8_t& auxChannel,
                           uint8_t& startStep, uint8_t& endStep) const;
  void setUserModeOverride(uint8_t userIndex, uint8_t auxChannel,
                           uint8_t startStep, uint8_t endStep);
  void clearUserModeOverride(uint8_t userIndex);

  // ---- USER2..USER4 → GoPro preset slot (0-based index in flat list) ----
  // userIndex 1=USER2, 2=USER3, 3=USER4. Defaults: 0, 1, 2.
  // Returns 0xFF when binding is disabled for that USER mode.
  static constexpr uint8_t PRESET_SLOT_DISABLED = 0xFF;
  uint8_t getUserPresetSlot(uint8_t userIndex) const;
  void setUserPresetSlot(uint8_t userIndex, uint8_t presetIndex);
  void clearUserPresetSlot(uint8_t userIndex); // restore default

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
