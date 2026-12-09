#pragma once

#include <Arduino.h>
#include <Preferences.h>
#include "config.h"
#include <nvs.h>
#include <nvs_flash.h>

/**
 * AppSettings – persistente NVS-Werte (Namespace "goprobridge")
 * Alles static: kein Objekt nötig.
 *
 * Keys: um0..um3, up1..up3, fc_link, lic_hash, …
 * Branch: feature/optimize-ble-connection-workflow
 */
class AppSettings {
public:
  static bool begin();

  // ---- USER mode range overrides ----
  static bool getUserModeOverride(uint8_t userIndex, uint8_t& auxChannel,
                                  uint8_t& startStep, uint8_t& endStep);
  static void setUserModeOverride(uint8_t userIndex, uint8_t auxChannel,
                                  uint8_t startStep, uint8_t endStep);
  static void clearUserModeOverride(uint8_t userIndex);

  // ---- USER2..USER4 → GoPro preset slot ----
  static constexpr uint8_t PRESET_SLOT_DISABLED = 0xFF;
  static uint8_t getUserPresetSlot(uint8_t userIndex);
  static void setUserPresetSlot(uint8_t userIndex, uint8_t presetIndex);
  static void clearUserPresetSlot(uint8_t userIndex);

  // ---- Camera selection ----
  static constexpr uint8_t CAMERA_GOPRO = 0;
  static constexpr uint8_t CAMERA_BLACKMAGIC = 1;
  static uint8_t getCameraType();
  static void setCameraType(uint8_t type);

  // ---- FC link mode ----
  static uint8_t getFcLinkMode();
  static void setFcLinkMode(uint8_t mode);
  static bool isKissPassthrough() {
    return getFcLinkMode() == FC_LINK_KISS_PASSTHROUGH;
  }

  // ---- License ----
  static String getLicenseHash();
  static void setLicenseHash(const String& hash);
  static void clearLicenseHash();

  /** Alle Keys im NVS-Namespace "goprobridge" loggen. */
  static void printAll();

private:
  static constexpr const char* NS = "goprobridge";
  static constexpr const char* KEY_LIC = "lic_hash";
  static constexpr const char* KEY_FC_LINK = "fc_link";
  static constexpr const char* KEY_CAMERA = "camera";
};
