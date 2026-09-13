/**
 * Camera.cpp – Payload-Builder + Response-Parser (kein BLE)
 */

#include "Camera.h"
#include "GoProProtocol.h"

// ---- Labels ----

const char *Camera::videoResolutionLabel() const
{
  switch (videoResolution_)
  {
  case 1:
    return "4K";
  case 4:
    return "2.7K";
  case 6:
    return "2.7K 4:3";
  case 7:
    return "1440";
  case 9:
    return "1080";
  case 12:
    return "720";
  case 18:
    return "4K 4:3";
  case 21:
    return "5.6K";
  case 24:
    return "5K";
  case 25:
    return "5K 4:3";
  case 26:
    return "5.3K 8:7";
  case 27:
    return "5.3K 4:3";
  case 28:
    return "4K 8:7";
  case 31:
    return "8K";
  case 35:
    return "5.3K 21:9";
  case 36:
    return "4K 21:9";
  case 37:
    return "4K 1:1";
  case 38:
    return "900";
  case 39:
    return "4K SPH";
  case 40:
    return "8K 4:3";
  case 44:
    return "1440 4:3";
  case 100:
    return "5.3K";
  case 107:
    return "5.3K 8:7 V2";
  case 108:
    return "4K 8:7 V2";
  case 109:
    return "4K 9:16 V2";
  case 110:
    return "1080 9:16 V2";
  case 111:
    return "2.7K 4:3 V2";
  case 112:
    return "4K 4:3 V2";
  case 113:
    return "5.3K 4:3 V2";
  default:
    return "?";
  }
}

const char *Camera::framesPerSecondLabel() const
{
  switch (framesPerSecond_)
  {
  case 0:
    return "240";
  case 1:
    return "120";
  case 2:
    return "100";
  case 3:
    return "90";
  case 5:
    return "60";
  case 6:
    return "50";
  case 8:
    return "30";
  case 9:
    return "25";
  case 10:
    return "24";
  case 13:
    return "200";
  case 15:
    return "400";
  case 16:
    return "360";
  case 17:
    return "300";
  case 18:
    return "480";
  case 19:
    return "960";
  case 20:
    return "800";
  default:
    return "?";
  }
}

// ---- Payload builders ----

size_t Camera::buildShutter(bool on, uint8_t *out, size_t maxLen) const
{
  if (!out || maxLen < 4)
    return 0;
  out[0] = 0x03;
  out[1] = GoProProtocol::Command::SHUTTER;
  out[2] = 0x01;
  out[3] = on ? GoProProtocol::Value::SHUTTER_ON : GoProProtocol::Value::SHUTTER_OFF;
  return 4;
}

size_t Camera::buildQueryStatus(uint8_t *out, size_t maxLen) const
{
  static const uint8_t k[] = {
      0x09, GoProProtocol::Command::GET_STATUS_VALUES,
      GoProProtocol::Status::BATTERY_PERCENT,
      0x02, GoProProtocol::Status::ENCODING_ACTIVE,
      GoProProtocol::Status::ENCODING_DURATION,
      GoProProtocol::Status::SYSTEM_BUSY,
      GoProProtocol::Status::SD_REMAINING,
      GoProProtocol::Status::SD_CAPACITY,
      GoProProtocol::Status::REMAINING_VIDEO_TIME_2};
  if (!out || maxLen < sizeof(k))
    return 0;
  memcpy(out, k, sizeof(k));
  return sizeof(k);
}

size_t Camera::buildRegisterStatusUpdates(uint8_t *out, size_t maxLen) const
{
  static const uint8_t k[] = {
      0x09, GoProProtocol::Command::REGISTER_STATUS_UPDATES,
      GoProProtocol::Status::BATTERY_PERCENT,
      0x02, GoProProtocol::Status::ENCODING_ACTIVE,
      GoProProtocol::Status::ENCODING_DURATION,
      GoProProtocol::Status::SYSTEM_BUSY,
      GoProProtocol::Status::SD_REMAINING,
      GoProProtocol::Status::SD_CAPACITY,
      GoProProtocol::Status::REMAINING_VIDEO_TIME_2};
  if (!out || maxLen < sizeof(k))
    return 0;
  memcpy(out, k, sizeof(k));
  return sizeof(k);
}

size_t Camera::buildQuerySettings(uint8_t *out, size_t maxLen) const
{
  static const uint8_t k[] = {
      0x03, GoProProtocol::Command::GET_SETTING_VALUES,
      GoProProtocol::Setting::RESOLUTION, GoProProtocol::Setting::FPS};
  if (!out || maxLen < sizeof(k))
    return 0;
  memcpy(out, k, sizeof(k));
  return sizeof(k);
}

size_t Camera::buildRegisterSettingUpdates(uint8_t *out, size_t maxLen) const
{
  static const uint8_t k[] = {0x01, GoProProtocol::Command::REGISTER_SETTING_UPDATES};
  if (!out || maxLen < sizeof(k))
    return 0;
  memcpy(out, k, sizeof(k));
  return sizeof(k);
}

size_t Camera::buildQueryHardwareInfo(uint8_t *out, size_t maxLen) const
{
  if (!out || maxLen < 2)
    return 0;
  out[0] = 0x01;
  out[1] = GoProProtocol::Command::HARDWARE_INFO;
  return 2;
}

size_t Camera::buildQueryAvailablePresets(uint8_t *out, size_t maxLen) const
{
  static const uint8_t k[] = {
      0x06,
      GoProProtocol::Proto::PRESET_STATUS_FEATURE,
      GoProProtocol::Proto::GET_PRESET_STATUS,
      0x18, 0x01,
      0x20, 0x01};
  if (!out || maxLen < sizeof(k))
    return 0;
  memcpy(out, k, sizeof(k));
  return sizeof(k);
}

size_t Camera::buildQuerySingleStatus(uint8_t queryId, uint8_t *out, size_t maxLen) const
{
  if (!out || maxLen < 3)
    return 0;
  out[0] = 0x02;
  out[1] = GoProProtocol::Command::GET_STATUS_VALUES;
  out[2] = queryId;
  return 3;
}

size_t Camera::buildQuerySingleSetting(uint8_t queryId, uint8_t *out, size_t maxLen) const
{
  if (!out || maxLen < 3)
    return 0;
  out[0] = 0x02;
  out[1] = GoProProtocol::Command::GET_SETTING_VALUES;
  out[2] = queryId;
  return 3;
}

size_t Camera::buildLoadPreset(uint32_t presetId, uint8_t *out, size_t maxLen) const
{
  if (!out || maxLen < 7)
    return 0;
  out[0] = 0x06;
  out[1] = GoProProtocol::Command::LOAD_PRESET;
  out[2] = 0x04;
  out[3] = static_cast<uint8_t>((presetId >> 24) & 0xFF);
  out[4] = static_cast<uint8_t>((presetId >> 16) & 0xFF);
  out[5] = static_cast<uint8_t>((presetId >> 8) & 0xFF);
  out[6] = static_cast<uint8_t>(presetId & 0xFF);
  return 7;
}

size_t Camera::buildSetSetting(uint8_t settingId, const uint8_t *value, uint8_t valueLen,
                               uint8_t *out, size_t maxLen) const
{
  if (!out || !value || valueLen == 0 || valueLen > 16)
    return 0;
  const uint8_t body = 2 + valueLen;
  if (maxLen < static_cast<size_t>(body + 1))
    return 0;
  out[0] = body;
  out[1] = settingId;
  out[2] = valueLen;
  memcpy(&out[3], value, valueLen);
  return static_cast<size_t>(body + 1);
}

// ---- Camera preset data ----

void Camera::clearPresets()
{
  presetCount_ = 0;
  presetGroupCount_ = 0;
  for (uint8_t i = 0; i < MAX_PRESETS; ++i)
    presetList_[i] = PresetInfo{};
  for (uint8_t i = 0; i < MAX_PRESET_GROUPS; ++i)
    presetGroupList_[i] = PresetGroupInfo{};
}

const Camera::PresetInfo *Camera::getPreset(uint8_t index) const
{
  return index < presetCount_ ? &presetList_[index] : nullptr;
}

uint32_t Camera::getPresetId(uint8_t index) const
{
  return index < presetCount_ ? static_cast<uint32_t>(presetList_[index].id) : 0;
}

const Camera::PresetGroupInfo *Camera::getPresetGroup(uint8_t index) const
{
  return index < presetGroupCount_ ? &presetGroupList_[index] : nullptr;
}

void Camera::addPreset(const PresetInfo &preset)
{
  if (presetCount_ >= MAX_PRESETS)
    return;
  presetList_[presetCount_++] = preset;
}

void Camera::applyPresetIds(const PresetIdParser &parser)
{
  clearPresets();
  for (uint8_t i = 0; i < parser.count(); ++i)
  {
    PresetInfo preset;
    preset.id = static_cast<int32_t>(parser.id(i));
    addPreset(preset);
  }

  if (debugEnabled_)
  {
    SerialDebug.printf("=== Available Preset IDs: %u ===\n", presetCount_);
    for (uint8_t i = 0; i < presetCount_; ++i)
      SerialDebug.printf("  [%u] id=%lu%s\n", i,
                         static_cast<unsigned long>(getPresetId(i)),
                         getPresetId(i) == currentPresetId_ ? " ACTIVE" : "");
  }
}

// ---- Response parsers ----

void Camera::onCommandResponse(uint8_t *data, size_t length)
{
  if (!data || length < 2){
    SerialDebug.printf("Camera::onCommandResponse: Invalid data or length\n");
    return;
  }

  lastCmdId_ = data[0];
  lastCmdStatus_ = data[1];
  cmdResponseReceived_ = true;

  SerialDebug.printf("Camera::Cmd response: ID=0x%02X Status=0x%02X (%s) len=%u\n",  lastCmdId_, lastCmdStatus_, lastCmdStatus_ == GoProProtocol::Value::SUCCESS ? "SUCCESS" : "ERROR",  static_cast<unsigned>(length));
  
  if (lastCmdStatus_ != GoProProtocol::Value::SUCCESS)
    return;

  if (lastCmdId_ == GoProProtocol::Command::HARDWARE_INFO && length >= 4)
  {
    size_t i = 2;
    auto readField = [&](std::string &dest) -> bool
    {
      if (i >= length)
        return false;
      uint8_t len = data[i++];
      if (len > 64 || i + len > length)
        return false;
      dest.assign(reinterpret_cast<const char *>(data + i), len);
      i += len;
      return true;
    };

    uint8_t mnLen = data[i++];
    if (mnLen > 16 || i + mnLen > length)
      return;
    if (mnLen >= 1)
      modelNumber_ = data[i];
    i += mnLen;
    if (!readField(modelName_))
      return;
    std::string deprecated;
    readField(deprecated);
    readField(firmwareVersion_);
    readField(serialNumber_);

    SerialDebug.printf("Model  : %s (nr %u)\n", modelName_.c_str(), modelNumber_);
    SerialDebug.printf("FW     : %s\n", firmwareVersion_.c_str());
    SerialDebug.printf("Serial : %s\n", serialNumber_.c_str());
  }
}

void Camera::onSettingResponse(uint8_t *data, size_t length)
{
  if (!data || length < 2)
    return;
  lastSettingId_ = data[0];
  lastSettingStatus_ = data[1];
  settingResponseReceived_ = true;
  SerialDebug.printf("→ Setting response: ID=0x%02X Status=0x%02X (%s)\n",
                     lastSettingId_, lastSettingStatus_,
                     lastSettingStatus_ == GoProProtocol::Value::SUCCESS ? "SUCCESS" : "ERROR");
}

void Camera::onQuerySettingValuesResponse(uint8_t *data, size_t length)
{
  size_t i = 2;
  while (i + 1 < length)
  {
    const uint8_t settingId = data[i++];
    const uint8_t valueLen = data[i++];
    if (i + valueLen > length)
      break;
    switch (settingId)
    {
    case GoProProtocol::Setting::RESOLUTION:
      if (valueLen >= 1)
        videoResolution_ = data[i];
      break;
    case GoProProtocol::Setting::FPS:
      if (valueLen >= 1)
        framesPerSecond_ = data[i];
      break;
    default:
      SerialDebug.printf("  Unsupported setting ID: 0x%02X (len=%u)\n", settingId, valueLen);
      break;
    }
    i += valueLen;
  }
}

void Camera::onQueryStatusValuesResponse(uint8_t *data, size_t length)
{
  size_t i = 2;
  while (i + 1 < length)
  {
    const uint8_t statusId = data[i++];
    const uint8_t valueLen = data[i++];
    if (i + valueLen > length)
      break;

    switch (statusId)
    {
    case GoProProtocol::Status::BATTERY_PERCENT:
      if (valueLen >= 1)
        batteryPercent_ = data[i];
      break;
    case GoProProtocol::Status::ENCODING_ACTIVE:
      if (valueLen == 1)
        encodingActive_ = (data[i] != 0);
      break;
    case GoProProtocol::Status::ENCODING_DURATION:
    {
      uint32_t v = 0;
      for (uint8_t j = 0; j < valueLen && j < 4; ++j)
        v = (v << 8) | data[i + j];
      encodingDurationSeconds_ = v;
      break;
    }
    case GoProProtocol::Status::SD_REMAINING:
    {
      uint32_t v = 0;
      for (uint8_t j = 0; j < valueLen && j < 4; ++j)
        v = (v << 8) | data[i + j];
      sdRemaining_ = v;
      break;
    }
    case GoProProtocol::Status::SD_CAPACITY:
    {
      uint32_t v = 0;
      for (uint8_t j = 0; j < valueLen && j < 4; ++j)
        v = (v << 8) | data[i + j];
      sdCapacity_ = v;
      break;
    }
    case GoProProtocol::Status::REMAINING_VIDEO_TIME_1:
      break;
    case GoProProtocol::Status::REMAINING_VIDEO_TIME_2:
      if (valueLen == 4)
        remainingVideoSeconds_ = (uint32_t)data[i] << 24 | (uint32_t)data[i + 1] << 16 |
                                 (uint32_t)data[i + 2] << 8 | (uint32_t)data[i + 3];
      break;
    case GoProProtocol::Status::BATTERY_BARS:
      if (valueLen >= 1)
        batteryBars_ = data[i];
      break;
    case GoProProtocol::Status::SYSTEM_BUSY:
      if (valueLen == 1)
        systemBusy_ = (data[i] != 0);
      break;
    case GoProProtocol::Status::CURRENT_PRESET_ID:
      if (valueLen >= 1 && valueLen <= 4)
      {
        uint32_t v = 0;
        for (uint8_t j = 0; j < valueLen; ++j)
          v = (v << 8) | data[i + j];
        currentPresetId_ = v;
      }
      break;
    default:
      break;
    }
    i += valueLen;
  }
}

void Camera::onQuerySettingCapabilitiesResponse(uint8_t *data, size_t length)
{
  size_t i = 2;
  while (i + 1 < length)
  {
    const uint8_t settingId = data[i++];
    const uint8_t valueLen = data[i++];
    if (i + valueLen > length)
      break;
    SerialDebug.printf("Setting id: %02X\n", settingId);
    for (uint8_t j = 0; j < valueLen; ++j)
      SerialDebug.printf("%02X ", data[i + j]);
    SerialDebug.printf("\n");
    i += valueLen;
  }
}

void Camera::onQueryResponse(uint8_t *data, size_t length)
{
  if (!data || length < 2)
  {
    SerialDebug.printf("Query response too short\n");
    return;
  }

  // Lightweight preset parsing: only extract uint32 preset IDs.
  if (data[0] == GoProProtocol::Proto::PRESET_STATUS_FEATURE &&
      data[1] == GoProProtocol::Proto::GET_PRESET_STATUS_RESPONSE)
  {
    static PresetIdParser parser;
    if (!parser.parse(data, length))
    {
      SerialDebug.printf("Failed to parse preset IDs\n");
      return;
    }
    applyPresetIds(parser);
    return;
  }

  const uint8_t queryId = data[0];
  const uint8_t status = data[1];

  SerialDebug.printf("Query ID: 0x%02X  Status: 0x%02X (%s)\n",
                     queryId, status,
                     status == GoProProtocol::Value::SUCCESS ? "SUCCESS" : "ERROR");

  if (status != GoProProtocol::Value::SUCCESS)
    return;

  switch (queryId)
  {
  case GoProProtocol::Command::GET_SETTING_VALUES:
    onQuerySettingValuesResponse(data, length);
    break;
  case GoProProtocol::Command::GET_STATUS_VALUES:
    onQueryStatusValuesResponse(data, length);
    break;
  case GoProProtocol::Command::GET_SETTING_CAPABILITIES:
    onQuerySettingCapabilitiesResponse(data, length);
    break;
  case GoProProtocol::Command::REGISTER_SETTING_UPDATES:
    onQuerySettingValuesResponse(data, length);
    break;
  case GoProProtocol::Command::REGISTER_STATUS_UPDATES:
    onQueryStatusValuesResponse(data, length);
    break;
  case GoProProtocol::Command::SETTING_VALUE_UPDATE:
    onQuerySettingValuesResponse(data, length);
    break;
  case GoProProtocol::Command::STATUS_VALUE_UPDATE:
    onQueryStatusValuesResponse(data, length);
    break;
  default:
    SerialDebug.printf("Unsupported query ID: 0x%02X\n", queryId);
    break;
  }
}

// ---- Custom OSD messages (uppercase, CAMLINK-style) ----

static void osdToUpper(char *s)
{
  for (; s && *s; ++s)
    if (*s >= 'a' && *s <= 'z')
      *s = (char)(*s - 'a' + 'A');
}

void Camera::getCustomOsdMsg1(char *out, size_t outLen) const
{
  if (!out || outLen == 0)
    return;
  if (encodingActive_)
  {
    uint32_t mm = encodingDurationSeconds_ / 60;
    uint32_t ss = encodingDurationSeconds_ % 60;
    snprintf(out, outLen, "REC %lu:%02lu", (unsigned long)mm, (unsigned long)ss);
  }
  else
    snprintf(out, outLen, "REC OFF");
  osdToUpper(out);
}

void Camera::getCustomOsdMsg2(char *out, size_t outLen) const
{
  if (!out || outLen == 0)
    return;
  uint32_t h = remainingVideoSeconds_ / 3600;
  uint32_t m = (remainingVideoSeconds_ % 3600) / 60;
  if (remainingVideoSeconds_ == 0)
    snprintf(out, outLen, "%u%% --", batteryPercent_);
  else if (h > 0)
    snprintf(out, outLen, "%u%% %luH%02luM", batteryPercent_, (unsigned long)h, (unsigned long)m);
  else
    snprintf(out, outLen, "%u%% %luM", batteryPercent_, (unsigned long)m);
  osdToUpper(out);
}

void Camera::getCustomOsdMsg3(char *out, size_t outLen) const
{
  if (!out || outLen == 0)
    return;
  const char *res = videoResolutionLabel();
  const char *fps = framesPerSecondLabel();
  if (res[0] == '?' && fps[0] == '?')
    snprintf(out, outLen, "-- --");
  else
    snprintf(out, outLen, "%s %s", res, fps);
  osdToUpper(out);
}

void Camera::getCustomOsdMsg4(char *out, size_t outLen) const
{
  if (!out || outLen == 0)
    return;
  if (modelName_.empty())
    snprintf(out, outLen, "GOPRO");
  else
  {
    char tmp[16];
    size_t j = 0;
    for (size_t i = 0; i < modelName_.size() && j < 6; ++i)
    {
      char ch = modelName_[i];
      if (ch == ' ')
        continue;
      tmp[j++] = ch;
    }
    tmp[j] = '\0';
    snprintf(out, outLen, "%s", tmp);
  }
  osdToUpper(out);
}
