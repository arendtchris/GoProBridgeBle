#include "AppSettings.h"

namespace {
static const char* userModeKey(uint8_t userIndex) {
  static const char* const keys[] = {"um0", "um1", "um2", "um3"};
  return userIndex < 4 ? keys[userIndex] : nullptr;
}

// USER2..4 only (userIndex 1..3)
static const char* userPresetKey(uint8_t userIndex) {
  static const char* const keys[] = {nullptr, "up1", "up2", "up3"};
  return (userIndex >= 1 && userIndex <= 3) ? keys[userIndex] : nullptr;
}

static uint8_t defaultPresetSlot(uint8_t userIndex) {
  // USER2→0, USER3→1, USER4→2
  if (userIndex >= 1 && userIndex <= 3)
    return static_cast<uint8_t>(userIndex - 1);
  return AppSettings::PRESET_SLOT_DISABLED;
}
} // namespace

bool AppSettings::begin() {
  if (!prefs_.begin(NS, true)) {
    // Namespace anlegen
    if (!prefs_.begin(NS, false)) return false;
    prefs_.end();
    if (!prefs_.begin(NS, true)) return false;
  }
  rcShutterChannel_ = prefs_.getUChar(KEY_RC_CH, MSP_RC_SHUTTER_CH);
  prefs_.end();
  if (rcShutterChannel_ > 15) rcShutterChannel_ = MSP_RC_SHUTTER_CH;
  ready_ = true;
  return true;
}

bool AppSettings::openRead() {
  return prefs_.begin(NS, true);
}

bool AppSettings::openWrite() {
  return prefs_.begin(NS, false);
}

void AppSettings::close() {
  prefs_.end();
}

void AppSettings::setRcShutterChannel(uint8_t ch) {
  if (ch > 15) ch = MSP_RC_SHUTTER_CH;
  rcShutterChannel_ = ch;
  if (openWrite()) {
    prefs_.putUChar(KEY_RC_CH, ch);
    close();
  }
}

bool AppSettings::getUserModeOverride(uint8_t userIndex, uint8_t& auxChannel,
                                      uint8_t& startStep, uint8_t& endStep) const {
  const char* key = userModeKey(userIndex);
  if (!key) return false;

  Preferences p;
  if (!p.begin(NS, true)) return false;

  const uint32_t packed = p.getUInt(key, 0xFFFFFFFFUL);
  p.end();

  if (packed == 0xFFFFFFFFUL) return false;

  auxChannel = (uint8_t)(packed & 0xFFU);
  startStep = (uint8_t)((packed >> 8) & 0xFFU);
  endStep = (uint8_t)((packed >> 16) & 0xFFU);

  return auxChannel < 12 && startStep <= endStep && endStep <= 48;
}

void AppSettings::setUserModeOverride(uint8_t userIndex, uint8_t auxChannel,
                                      uint8_t startStep, uint8_t endStep) {
  const char* key = userModeKey(userIndex);
  if (!key) return;
  if (auxChannel >= 12 || startStep > 48 || endStep > 48 || startStep > endStep)
    return;

  const uint32_t packed = (uint32_t)auxChannel
                        | ((uint32_t)startStep << 8)
                        | ((uint32_t)endStep << 16);

  if (openWrite()) {
    prefs_.putUInt(key, packed);
    close();
  }
}

void AppSettings::clearUserModeOverride(uint8_t userIndex) {
  const char* key = userModeKey(userIndex);
  if (!key) return;

  if (openWrite()) {
    prefs_.remove(key);
    close();
  }
}

uint8_t AppSettings::getUserPresetSlot(uint8_t userIndex) const {
  const char* key = userPresetKey(userIndex);
  if (!key)
    return PRESET_SLOT_DISABLED;

  Preferences p;
  if (!p.begin(NS, true))
    return defaultPresetSlot(userIndex);

  // 0xFE = never written → use default. 0xFF = explicitly disabled.
  const uint8_t v = p.getUChar(key, 0xFE);
  p.end();

  if (v == 0xFE)
    return defaultPresetSlot(userIndex);
  return v;
}

void AppSettings::setUserPresetSlot(uint8_t userIndex, uint8_t presetIndex) {
  const char* key = userPresetKey(userIndex);
  if (!key)
    return;
  // allow 0..31 or DISABLED
  if (presetIndex != PRESET_SLOT_DISABLED && presetIndex > 31)
    return;

  if (openWrite()) {
    prefs_.putUChar(key, presetIndex);
    close();
  }
}

void AppSettings::clearUserPresetSlot(uint8_t userIndex) {
  const char* key = userPresetKey(userIndex);
  if (!key)
    return;

  if (openWrite()) {
    prefs_.remove(key);
    close();
  }
}

String AppSettings::getLicenseHash() const {
  Preferences p;
  if (!p.begin(NS, true)) return String();
  String s = p.getString(KEY_LIC, "");
  p.end();
  return s;
}

void AppSettings::setLicenseHash(const String& hash) {
  if (openWrite()) {
    prefs_.putString(KEY_LIC, hash);
    close();
  }
}

void AppSettings::clearLicenseHash() {
  if (openWrite()) {
    prefs_.remove(KEY_LIC);
    close();
  }
}
