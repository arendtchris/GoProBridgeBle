#include "AppSettings.h"

namespace {
// Ordnet USER1-4 ihren NVS-Schlüsseln für AUX-Bereichsüberschreibungen zu.
static const char* userModeKey(uint8_t userIndex) {
  static const char* const keys[] = {"um0", "um1", "um2", "um3"};
  return userIndex < 4 ? keys[userIndex] : nullptr;
}

// Liefert für USER2-4 den NVS-Schlüssel der Preset-Zuordnung.
static const char* userPresetKey(uint8_t userIndex) {
  static const char* const keys[] = {nullptr, "up1", "up2", "up3"};
  return (userIndex >= 1 && userIndex <= 3) ? keys[userIndex] : nullptr;
}

// Liefert den Standard-Preset-Slot oder den deaktivierten Wert für USER1/ungültige Indizes.
static uint8_t defaultPresetSlot(uint8_t userIndex) {
  if (userIndex >= 1 && userIndex <= 3)
    return static_cast<uint8_t>(userIndex - 1);
  return AppSettings::PRESET_SLOT_DISABLED;
}
} // namespace

bool AppSettings::begin() {
  if (!prefs_.begin(NS, true)) {
    if (!prefs_.begin(NS, false)) return false;
    prefs_.end();
    if (!prefs_.begin(NS, true)) return false;
  }
  prefs_.end();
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

bool AppSettings::getUserModeOverride(uint8_t userIndex, uint8_t& auxChannel,  uint8_t& startStep, uint8_t& endStep) const {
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

void AppSettings::setUserModeOverride(uint8_t userIndex, uint8_t auxChannel, uint8_t startStep, uint8_t endStep) {
  const char* key = userModeKey(userIndex);
  if (!key) return;
  if (auxChannel >= 12 || startStep > 48 || endStep > 48 || startStep > endStep)
    return;

  const uint32_t packed = (uint32_t)auxChannel | ((uint32_t)startStep << 8) | ((uint32_t)endStep << 16);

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

uint8_t AppSettings::getFcLinkMode() const {
  Preferences p;
  if (!p.begin(NS, true))
    return FC_LINK_BETAFLIGHT;
  const uint8_t v = p.getUChar(KEY_FC_LINK, FC_LINK_BETAFLIGHT);
  p.end();
  if (v == FC_LINK_KISS_PASSTHROUGH)
    return FC_LINK_KISS_PASSTHROUGH;
  return FC_LINK_BETAFLIGHT;
}

void AppSettings::setFcLinkMode(uint8_t mode) {
  if (mode != FC_LINK_BETAFLIGHT && mode != FC_LINK_KISS_PASSTHROUGH)
    return;
  if (openWrite()) {
    prefs_.putUChar(KEY_FC_LINK, mode);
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


void AppSettings::printAll()
{
  Serial.println(F("--- NVS namespace \"goprobridge\" ---"));

  nvs_iterator_t it = nullptr;
  esp_err_t err = nvs_entry_find(NVS_DEFAULT_PART_NAME, NS, NVS_TYPE_ANY, &it);

  if (err != ESP_OK || it == nullptr) {
    Serial.println(F("  (empty or not available)"));
    Serial.println(F("--------------------------------"));
    return;
  }

  while (err == ESP_OK) {
    nvs_entry_info_t info;
    nvs_entry_info(it, &info);

    Preferences p;
    if (!p.begin(NS, true)) {
      Serial.printf("  %s: (open failed)\n", info.key);
      err = nvs_entry_next(&it);
      continue;
    }

    switch (info.type) {
      case NVS_TYPE_U8:
        Serial.printf("  %s = %u (u8)\n", info.key, (unsigned)p.getUChar(info.key));
        break;
      case NVS_TYPE_U16:
        Serial.printf("  %s = %u (u16)\n", info.key, (unsigned)p.getUShort(info.key));
        break;
      case NVS_TYPE_U32:
        Serial.printf("  %s = %lu (u32)\n", info.key, (unsigned long)p.getUInt(info.key));
        break;
      case NVS_TYPE_I32:
        Serial.printf("  %s = %ld (i32)\n", info.key, (long)p.getInt(info.key));
        break;
      case NVS_TYPE_STR: {
        String s = p.getString(info.key, "");
        Serial.printf("  %s = \"%s\" (str)\n", info.key, s.c_str());
        break;
      }
      case NVS_TYPE_BLOB: {
        uint8_t buf[64];
        size_t n = p.getBytes(info.key, buf, sizeof(buf));
        Serial.printf("  %s = [", info.key);
        for (size_t i = 0; i < n; i++)
          Serial.printf("%02X%s", buf[i], i + 1 < n ? " " : "");
        Serial.printf("] (blob %u bytes)\n", (unsigned)n);
        break;
      }
      default:
        Serial.printf("  %s = (type %u)\n", info.key, (unsigned)info.type);
        break;
    }
    p.end();
    err = nvs_entry_next(&it);
  }

  nvs_release_iterator(it);
  Serial.println(F("--------------------------------"));
}