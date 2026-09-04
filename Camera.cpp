/**
 * Camera.cpp – Payload-Builder + Response-Parser (kein BLE)
 */

#include "Camera.h"

// ---- Labels ----

const char* Camera::videoResolutionLabel() const {
  switch (videoResolution_) {
    case 1:   return "4K";
    case 4:   return "2.7K";
    case 6:   return "2.7K 4:3";
    case 7:   return "1440";
    case 9:   return "1080";
    case 12:  return "720";
    case 18:  return "4K 4:3";
    case 21:  return "5.6K";
    case 24:  return "5K";
    case 25:  return "5K 4:3";
    case 26:  return "5.3K 8:7";
    case 27:  return "5.3K 4:3";
    case 28:  return "4K 8:7";
    case 31:  return "8K";
    case 35:  return "5.3K 21:9";
    case 36:  return "4K 21:9";
    case 37:  return "4K 1:1";
    case 38:  return "900";
    case 39:  return "4K SPH";
    case 40:  return "8K 4:3";
    case 44:  return "1440 4:3";
    case 100: return "5.3K";
    case 107: return "5.3K 8:7 V2";
    case 108: return "4K 8:7 V2";
    case 109: return "4K 9:16 V2";
    case 110: return "1080 9:16 V2";
    case 111: return "2.7K 4:3 V2";
    case 112: return "4K 4:3 V2";
    case 113: return "5.3K 4:3 V2";
    default:  return "?";
  }
}

const char* Camera::framesPerSecondLabel() const {
  switch (framesPerSecond_) {
    case 0:  return "240";
    case 1:  return "120";
    case 2:  return "100";
    case 3:  return "90";
    case 5:  return "60";
    case 6:  return "50";
    case 8:  return "30";
    case 9:  return "25";
    case 10: return "24";
    case 13: return "200";
    case 15: return "400";
    case 16: return "360";
    case 17: return "300";
    case 18: return "480";
    case 19: return "960";
    case 20: return "800";
    default: return "?";
  }
}

// ---- Payload builders ----

size_t Camera::buildShutter(bool on, uint8_t* out, size_t maxLen) const {
  if (!out || maxLen < 4) return 0;
  out[0] = 0x03;
  out[1] = 0x01;
  out[2] = 0x01;
  out[3] = on ? 0x01 : 0x00;
  return 4;
}

size_t Camera::buildQueryStatus(uint8_t* out, size_t maxLen) const {
  static const uint8_t k[] = {
    0x09, 0x13,
    0x46, 0x02, 0x0A, 0x0D, 0x08, 0x36, 0x75, 0x23
  };
  if (!out || maxLen < sizeof(k)) return 0;
  memcpy(out, k, sizeof(k));
  return sizeof(k);
}

size_t Camera::buildQuerySettings(uint8_t* out, size_t maxLen) const {
  static const uint8_t k[] = { 0x03, 0x12, 0x02, 0x03 };
  if (!out || maxLen < sizeof(k)) return 0;
  memcpy(out, k, sizeof(k));
  return sizeof(k);
}

size_t Camera::buildQueryHardwareInfo(uint8_t* out, size_t maxLen) const {
  if (!out || maxLen < 2) return 0;
  out[0] = 0x01;
  out[1] = 0x3C;
  return 2;
}

size_t Camera::buildQuerySingleStatus(uint8_t queryId, uint8_t* out, size_t maxLen) const {
  if (!out || maxLen < 3) return 0;
  out[0] = 0x02;
  out[1] = 0x13;
  out[2] = queryId;
  return 3;
}

size_t Camera::buildQuerySingleSetting(uint8_t queryId, uint8_t* out, size_t maxLen) const {
  if (!out || maxLen < 3) return 0;
  out[0] = 0x02;
  out[1] = 0x12;
  out[2] = queryId;
  return 3;
}

size_t Camera::buildSetSetting(uint8_t settingId, const uint8_t* value, uint8_t valueLen,
                               uint8_t* out, size_t maxLen) const {
  if (!out || !value || valueLen == 0 || valueLen > 16) return 0;
  const uint8_t body = 2 + valueLen;
  if (maxLen < (size_t)(body + 1)) return 0;
  out[0] = body;
  out[1] = settingId;
  out[2] = valueLen;
  memcpy(&out[3], value, valueLen);
  return (size_t)(body + 1);
}

// ---- Response parsers ----

void Camera::onCommandResponse(uint8_t* data, size_t length) {
  if (!data || length < 3) return;

  lastCmdId_ = data[1];
  lastCmdStatus_ = data[2];
  cmdResponseReceived_ = true;

  if (debugEnabled_) {
    Serial.printf("→ Cmd response: ID=0x%02X Status=0x%02X (%s) len=%u\n",
                  lastCmdId_, lastCmdStatus_,
                  lastCmdStatus_ == 0x00 ? "SUCCESS" : "ERROR",
                  (unsigned)length);
  }

  if (lastCmdStatus_ != 0x00) return;

  if (lastCmdId_ == 0x3C && length >= 4) {
    size_t i = 3;
    auto readField = [&](std::string& dest) -> bool {
      if (i >= length) return false;
      uint8_t len = data[i++];
      if (len > 64 || i + len > length) return false;
      dest.assign(reinterpret_cast<const char*>(data + i), len);
      i += len;
      return true;
    };

    uint8_t mnLen = data[i++];
    if (mnLen > 16 || i + mnLen > length) return;
    if (mnLen >= 1) modelNumber_ = data[i];
    i += mnLen;

    if (!readField(modelName_)) return;
    std::string deprecated;
    readField(deprecated);
    readField(firmwareVersion_);
    readField(serialNumber_);

    if (debugEnabled_) {
      Serial.printf("  → Model  : %s (nr %u)\n", modelName_.c_str(), modelNumber_);
      Serial.printf("  → FW     : %s\n", firmwareVersion_.c_str());
      Serial.printf("  → Serial : %s\n", serialNumber_.c_str());
    }
  }
}

void Camera::onSettingResponse(uint8_t* data, size_t length) {
  if (!data || length < 3) return;
  lastSettingId_ = data[1];
  lastSettingStatus_ = data[2];
  settingResponseReceived_ = true;
  if (debugEnabled_) {
    Serial.printf("→ Setting response: ID=0x%02X Status=0x%02X (%s)\n",
                  lastSettingId_, lastSettingStatus_,
                  lastSettingStatus_ == 0x00 ? "SUCCESS" : "ERROR");
  }
}

void Camera::onQuerySettingValuesResponse(uint8_t* data, size_t length) {
  size_t i = 3;

  while (i + 1 < length) {
    const uint8_t settingId = data[i++];
    const uint8_t valueLen = data[i++];

    if (i + valueLen > length) break;

    switch (settingId) {
      case 0x02:
        if (valueLen >= 1) videoResolution_ = data[i];
        break;

      case 0x03:
        if (valueLen >= 1) framesPerSecond_ = data[i];
        break;

      default:
        if (debugEnabled_) {
          Serial.printf("  Unsupported setting ID: 0x%02X (len=%u)\n",
                        settingId, valueLen);
        }
        break;
    }

    i += valueLen;
  }
}

void Camera::onQueryStatusValuesResponse(uint8_t* data, size_t length) {
  size_t i = 3;

  while (i + 1 < length) {
    const uint8_t statusId = data[i++];
    const uint8_t valueLen = data[i++];

    if (i + valueLen > length) break;

    switch (statusId) {
      case 0x46:
        if (valueLen == 1) batteryPercent_ = data[i];
        break;

      case 0x0A:
        if (valueLen == 1) encodingActive_ = (data[i] != 0);
        break;

      case 0x0D: {
        uint32_t v = 0;
        if (valueLen == 4) {
          v = (uint32_t)data[i] << 24 | (uint32_t)data[i + 1] << 16 |
              (uint32_t)data[i + 2] << 8 | (uint32_t)data[i + 3];
        } else if (valueLen == 2) {
          v = (uint32_t)data[i] << 8 | data[i + 1];
        } else if (valueLen == 1) {
          v = data[i];
        }
        encodingDurationSeconds_ = v;
        break;
      }

      case 0x36: {
        uint32_t be = 0, le = 0;
        for (uint8_t j = 0; j < valueLen && j < 4; j++) {
          be = (be << 8) | data[i + j];
          le |= (uint32_t)data[i + j] << (8 * j);
        }
        sdRemaining_ = (be != 0) ? be : le;
        break;
      }

      case 0x75: {
        uint32_t be = 0, le = 0;
        for (uint8_t j = 0; j < valueLen && j < 4; j++) {
          be = (be << 8) | data[i + j];
          le |= (uint32_t)data[i + j] << (8 * j);
        }
        sdCapacity_ = (be != 0) ? be : le;
        break;
      }

      case 0x22:
      case 0x23:
        if (valueLen == 4) {
          remainingVideoSeconds_ =
              (uint32_t)data[i] << 24 | (uint32_t)data[i + 1] << 16 |
              (uint32_t)data[i + 2] << 8 | (uint32_t)data[i + 3];
        }
        break;

      case 0x02:
        if (valueLen >= 1) batteryBars_ = data[i];
        break;

      case 0x08:
        if (valueLen == 1) systemBusy_ = (data[i] != 0);
        break;

      default:
        if (debugEnabled_) {
          Serial.printf("  Unsupported status ID: 0x%02X (len=%u)\n",
                        statusId, valueLen);
        }
        break;
    }

    i += valueLen;
  }
}

void Camera::onQuerySettingCapabilitiesResponse(uint8_t* data, size_t length) {
  size_t i = 3;

  while (i + 1 < length) {
    const uint8_t settingId = data[i++];
    const uint8_t valueLen = data[i++];

    if (i + valueLen > length) break;

    if (debugEnabled_) {
      Serial.printf("  Setting capability: ID=0x%02X len=%u value=",
                    settingId, valueLen);
      for (uint8_t j = 0; j < valueLen; ++j) {
        Serial.printf("%02X", data[i + j]);
        if (j + 1 < valueLen) Serial.print(" ");
      }
      Serial.println();
    }

    i += valueLen;
  }
}

void Camera::onQueryResponse(uint8_t* data, size_t length) {
  if (length < 3) {
    if (debugEnabled_) Serial.println("Query response too short");
    return;
  }

  const uint8_t queryId = data[1];
  const uint8_t status  = data[2];

  if (debugEnabled_) {
    Serial.printf("Query ID: 0x%02X  Status: 0x%02X (%s)\n",
                  queryId, status, status == 0x00 ? "SUCCESS" : "ERROR");
  }

  if (status != 0x00) return;

  switch (queryId) {
    case 0x12:
      onQuerySettingValuesResponse(data, length);
      break;

    case 0x13:
      onQueryStatusValuesResponse(data, length);
      break;

    case 0x32:
      onQuerySettingCapabilitiesResponse(data, length);
      break;

    default:
      if (debugEnabled_) {
        Serial.printf("Unsupported query ID: 0x%02X\n", queryId);
      }
      break;
  }
}

// ---- Custom OSD messages (uppercase, CAMLINK-style) ----

static void osdToUpper(char* s) {
  for (; s && *s; ++s) {
    if (*s >= 'a' && *s <= 'z') *s = (char)(*s - 'a' + 'A');
  }
}

void Camera::getCustomOsdMsg1(char* out, size_t outLen) const {
  if (!out || outLen == 0) return;
  if (encodingActive_) {
    uint32_t mm = encodingDurationSeconds_ / 60;
    uint32_t ss = encodingDurationSeconds_ % 60;
    snprintf(out, outLen, "REC %lu:%02lu", (unsigned long)mm, (unsigned long)ss);
  } else {
    snprintf(out, outLen, "REC OFF");
  }
  osdToUpper(out);
}

void Camera::getCustomOsdMsg2(char* out, size_t outLen) const {
  if (!out || outLen == 0) return;
  uint32_t h = remainingVideoSeconds_ / 3600;
  uint32_t m = (remainingVideoSeconds_ % 3600) / 60;
  if (remainingVideoSeconds_ == 0) {
    snprintf(out, outLen, "%u%% --", batteryPercent_);
  } else if (h > 0) {
    snprintf(out, outLen, "%u%% %luH%02luM",
             batteryPercent_, (unsigned long)h, (unsigned long)m);
  } else {
    snprintf(out, outLen, "%u%% %luM",
             batteryPercent_, (unsigned long)m);
  }
  osdToUpper(out);
}

void Camera::getCustomOsdMsg3(char* out, size_t outLen) const {
  if (!out || outLen == 0) return;
  const char* res = videoResolutionLabel();
  const char* fps = framesPerSecondLabel();
  if (res[0] == '?' && fps[0] == '?') {
    snprintf(out, outLen, "-- --");
  } else {
    snprintf(out, outLen, "%s %s", res, fps);
  }
  osdToUpper(out);
}

void Camera::getCustomOsdMsg4(char* out, size_t outLen) const {
  if (!out || outLen == 0) return;
  if (modelName_.empty()) {
    snprintf(out, outLen, "GOPRO");
  } else {
    char tmp[16];
    size_t j = 0;
    for (size_t i = 0; i < modelName_.size() && j < 6; ++i) {
      char ch = modelName_[i];
      if (ch == ' ') continue;
      tmp[j++] = ch;
    }
    tmp[j] = '\0';
    snprintf(out, outLen, "%s", tmp);
  }
  osdToUpper(out);
}
