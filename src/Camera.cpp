/**
 * Camera.cpp – Payload-Builder + Response-Parser (kein BLE)
 */

#include "Camera.h"
#include "GoProProtocol.h"
#include "TlvReader.h"

// ---- Labels ----

const char *Camera::videoResolutionLabel() const
{
  switch (videoResolution_)
  {
  case 1: return "4K";
  case 4: return "2.7K";
  case 6: return "2.7K 4:3";
  case 7: return "1440";
  case 9: return "1080";
  case 12: return "720";
  case 18: return "4K 4:3";
  case 21: return "5.6K";
  case 24: return "5K";
  case 25: return "5K 4:3";
  case 26: return "5.3K 8:7";
  case 27: return "5.3K 4:3";
  case 28: return "4K 8:7";
  case 31: return "8K";
  case 35: return "5.3K 21:9";
  case 36: return "4K 21:9";
  case 37: return "4K 1:1";
  case 38: return "900";
  case 39: return "4K SPH";
  case 40: return "8K 4:3";
  case 44: return "1440 4:3";
  case 100: return "5.3K";
  case 107: return "5.3K 8:7 V2";
  case 108: return "4K 8:7 V2";
  case 109: return "4K 9:16 V2";
  case 110: return "1080 9:16 V2";
  case 111: return "2.7K 4:3 V2";
  case 112: return "4K 4:3 V2";
  case 113: return "5.3K 4:3 V2";
  default: return "?";
  }
}

const char *Camera::framesPerSecondLabel() const
{
  switch (framesPerSecond_)
  {
  case 0: return "240";
  case 1: return "120";
  case 2: return "100";
  case 3: return "90";
  case 5: return "60";
  case 6: return "50";
  case 8: return "30";
  case 9: return "25";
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

size_t Camera::buildShutter(bool on, uint8_t *out) const
{
  if (!out) return 0;
  out[0] = 0x03;
  out[1] = GoProProtocol::Command::SHUTTER;
  out[2] = 0x01;
  out[3] = on ? GoProProtocol::Value::SHUTTER_ON : GoProProtocol::Value::SHUTTER_OFF;
  return 4;
}

size_t Camera::buildQueryStatus(uint8_t *out) const
{
  if (!out) return 0;
  out[0] = 0x09;
  out[1] = GoProProtocol::Command::GET_STATUS_VALUES;
  out[2] = GoProProtocol::Status::BATTERY_PERCENT;
  out[3] = 0x02;
  out[4] = GoProProtocol::Status::ENCODING_ACTIVE;
  out[5] = GoProProtocol::Status::ENCODING_DURATION;
  out[6] = GoProProtocol::Status::SYSTEM_BUSY;
  out[7] = GoProProtocol::Status::SD_REMAINING;
  out[8] = GoProProtocol::Status::SD_CAPACITY;
  out[9] = GoProProtocol::Status::REMAINING_VIDEO_TIME_2;
  return 10;
}

size_t Camera::buildRegisterStatusUpdates(uint8_t *out) const
{
  if (!out) return 0;
  out[0] = 0x09;
  out[1] = GoProProtocol::Command::REGISTER_STATUS_UPDATES;
  out[2] = GoProProtocol::Status::BATTERY_PERCENT;
  out[3] = 0x02;
  out[4] = GoProProtocol::Status::ENCODING_ACTIVE;
  out[5] = GoProProtocol::Status::ENCODING_DURATION;
  out[6] = GoProProtocol::Status::SYSTEM_BUSY;
  out[7] = GoProProtocol::Status::SD_REMAINING;
  out[8] = GoProProtocol::Status::SD_CAPACITY;
  out[9] = GoProProtocol::Status::REMAINING_VIDEO_TIME_2;
  return 10;
}

size_t Camera::buildQuerySettings(uint8_t *out) const
{
  if (!out) return 0;
  out[0] = 0x03;
  out[1] = GoProProtocol::Command::GET_SETTING_VALUES;
  out[2] = GoProProtocol::Setting::RESOLUTION;
  out[3] = GoProProtocol::Setting::FPS;
  return 4;
}

size_t Camera::buildRegisterSettingUpdates(uint8_t *out) const
{
  if (!out) return 0;
  out[0] = 0x01;
  out[1] = GoProProtocol::Command::REGISTER_SETTING_UPDATES;
  return 2;
}

size_t Camera::buildQueryHardwareInfo(uint8_t *out) const
{
  if (!out) return 0;
  out[0] = 0x01;
  out[1] = GoProProtocol::Command::HARDWARE_INFO;
  return 2;
}

size_t Camera::buildQueryAvailablePresets(uint8_t *out) const
{
  if (!out) return 0;
  out[0] = 0x06;
  out[1] = GoProProtocol::Proto::PRESET_STATUS_FEATURE;
  out[2] = GoProProtocol::Proto::GET_PRESET_STATUS;
  out[3] = 0x18;
  out[4] = 0x01;
  out[5] = 0x20;
  out[6] = 0x01;
  return 7;
}

size_t Camera::buildQuerySingleStatus(uint8_t queryId, uint8_t *out) const
{
  if (!out) return 0;
  out[0] = 0x02;
  out[1] = GoProProtocol::Command::GET_STATUS_VALUES;
  out[2] = queryId;
  return 3;
}

size_t Camera::buildQuerySingleSetting(uint8_t queryId, uint8_t *out) const
{
  if (!out) return 0;
  out[0] = 0x02;
  out[1] = GoProProtocol::Command::GET_SETTING_VALUES;
  out[2] = queryId;
  return 3;
}

size_t Camera::buildQuerySettingCapabilities(uint8_t settingId, uint8_t *out) const
{
  if (!out) return 0;
  out[0] = 0x02;
  out[1] = GoProProtocol::Command::GET_SETTING_CAPABILITIES;
  out[2] = settingId;
  return 3;
}

const uint8_t* Camera::getSettingCapabilities(uint8_t settingId, uint8_t& count) const
{
  const SettingCapabilities& capabilities = capabilities_[settingId];

  if (!capabilities.valid)
  {
    count = 0;
    return nullptr;
  }

  count = capabilities.count;
  return capabilities.values;
}

uint8_t Camera::getSettingCapabilitiesRevision(uint8_t settingId) const
{
  return capabilities_[settingId].revision;
}

bool Camera::queueSettingCapabilitiesRequest(uint8_t settingId)
{
  if (capabilitiesQueryCount_ >= CAPABILITIES_QUERY_QUEUE_SIZE)
    return false;

  capabilitiesQueryIds_[capabilitiesQueryTail_] = settingId;
  capabilitiesQueryTail_ = (capabilitiesQueryTail_ + 1) % CAPABILITIES_QUERY_QUEUE_SIZE;
  ++capabilitiesQueryCount_;
  return true;
}

void Camera::cancelLastSettingCapabilitiesRequest()
{
  if (capabilitiesQueryCount_ == 0)
    return;

  capabilitiesQueryTail_ =
      (capabilitiesQueryTail_ + CAPABILITIES_QUERY_QUEUE_SIZE - 1) % CAPABILITIES_QUERY_QUEUE_SIZE;
  --capabilitiesQueryCount_;
}

size_t Camera::buildLoadPreset(uint32_t presetId, uint8_t *out) const
{
  if (!out) return 0;
  out[0] = 0x06;
  out[1] = GoProProtocol::Command::LOAD_PRESET;
  out[2] = 0x04;
  out[3] = static_cast<uint8_t>((presetId >> 24) & 0xFF);
  out[4] = static_cast<uint8_t>((presetId >> 16) & 0xFF);
  out[5] = static_cast<uint8_t>((presetId >> 8) & 0xFF);
  out[6] = static_cast<uint8_t>(presetId & 0xFF);
  return 7;
}

size_t Camera::buildSetSetting(uint8_t settingId, uint8_t value, uint8_t *out) const
{
  if (!out) return 0;
  out[0] = 0x03;
  out[1] = settingId;
  out[2] = 0x01;
  out[3] = value;
  return 4;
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

const char *Camera::getPresetTitleLabel(uint8_t index, char *buf, size_t bufLen) const
{
  const PresetInfo *p = getPreset(index);
  if (!p)
    return "?";
  return ProtoBuff::titleLabel(p->titleId, p->customName, buf, bufLen);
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

void Camera::applyPresetStatus(const ProtoBuff::PresetStatus &status)
{
  clearPresets();

  // Group summary (id + preset count only)
  for (uint8_t gi = 0; gi < status.groupCount && gi < MAX_PRESET_GROUPS; ++gi)
  {
    PresetGroupInfo g;
    g.id = status.groups[gi].id;
    g.presetCount = status.groups[gi].presetCount;
    presetGroupList_[presetGroupCount_++] = g;
  }

  // Copy into member array without a large stack temporary
  // (BLE notify path already has limited stack).
  for (uint8_t gi = 0; gi < status.groupCount; ++gi)
  {
    const ProtoBuff::PresetGroup& grp = status.groups[gi];
    for (uint8_t pi = 0; pi < grp.presetCount; ++pi)
    {
      if (presetCount_ >= MAX_PRESETS)
        break;
      const ProtoBuff::Preset& src = grp.presets[pi];
      PresetInfo info;
      info.id = src.id;
      info.groupId = grp.id;
      info.mode = src.mode;
      info.titleId = src.titleId;
      info.titleNumber = src.titleNumber;
      info.userDefined = src.userDefined;
      memcpy(info.customName, src.customName, sizeof(info.customName));
      addPreset(info);
    }
  }

  SerialDebug.printf("=== Presets: %u groups, %u presets ===\n",
                     presetGroupCount_, presetCount_);
  for (uint8_t i = 0; i < presetCount_; ++i)
  {
    const PresetInfo *p = getPreset(i);
    if (!p)
      continue;
    char titleBuf[16];
    const char *label = ProtoBuff::titleLabel(p->titleId, p->customName,
                                              titleBuf, sizeof(titleBuf));
    SerialDebug.printf("  [%u] id=%ld group=%ld mode=%ld title=%s%s\n",
                       i,
                       static_cast<long>(p->id),
                       static_cast<long>(p->groupId),
                       static_cast<long>(p->mode),
                       label,
                       static_cast<uint32_t>(p->id) == currentPresetId_ ? " ACTIVE" : "");
  }
}

// ---- Response parsers ----

void Camera::onCommandResponse(uint8_t *data, size_t length)
{
  if (!data || length < 2)
  {
    SerialDebug.printf("Camera::onCommandResponse: Invalid data or length\n");
    return;
  }

  lastCmdId_ = data[0];
  lastCmdStatus_ = data[1];
  cmdResponseReceived_ = true;

  SerialDebug.printf("Camera::Cmd response: ID=0x%02X Status=0x%02X (%s) len=%u\n",
                     lastCmdId_, lastCmdStatus_,
                     lastCmdStatus_ == GoProProtocol::Value::SUCCESS ? "SUCCESS" : "ERROR",
                     static_cast<unsigned>(length));

  if (lastCmdStatus_ != GoProProtocol::Value::SUCCESS)
    return;

  if (lastCmdId_ == GoProProtocol::Command::HARDWARE_INFO && length >= 4)
  {
    TlvReader reader(data + 2, length - 2);

    uint8_t modelNumberLength = 0;
    if (!reader.readByte(modelNumberLength) || modelNumberLength > 16 ||
        reader.remaining() < modelNumberLength)
      return;

    const uint8_t *modelNumber = nullptr;
    if (!reader.readBytes(modelNumber, modelNumberLength))
      return;
    if (modelNumberLength >= 1)
      modelNumber_ = modelNumber[0];

    if (!reader.readString(modelName_))
      return;

    std::string deprecated;
    reader.readString(deprecated);
    reader.readString(firmwareVersion_);
    reader.readString(serialNumber_);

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
  SerialDebug.printf("→ Setting response: ID=0x%02X Status=0x%02X (%s)\n", lastSettingId_, lastSettingStatus_, lastSettingStatus_ == GoProProtocol::Value::SUCCESS ? "SUCCESS" : "ERROR");
}

void Camera::onQuerySettingValuesResponse(uint8_t *data, size_t length)
{
  if (!data || length < 2)
    return;

  TlvReader reader(data + 2, length - 2);
  uint8_t settingId;
  uint8_t valueLen;
  const uint8_t *value;

  while (reader.read(settingId, value, valueLen))
  {
    switch (settingId)
    {
    case GoProProtocol::Setting::RESOLUTION:
      if (valueLen >= 1)
        videoResolution_ = value[0];
      break;
    case GoProProtocol::Setting::FPS:
      if (valueLen >= 1)
        framesPerSecond_ = value[0];
      break;
    default:
      SerialDebug.printf("  Unsupported setting ID: 0x%02X (len=%u)\n", settingId, valueLen);
      break;
    }
  }
}

void Camera::onQueryStatusValuesResponse(uint8_t *data, size_t length)
{
  if (!data || length < 2)
    return;

  TlvReader reader(data + 2, length - 2);
  uint8_t statusId;
  uint8_t valueLen;
  const uint8_t *value;

  while (reader.read(statusId, value, valueLen))
  {
    switch (statusId)
    {
    case GoProProtocol::Status::BATTERY_PERCENT:
      if (valueLen >= 1)
        batteryPercent_ = value[0];
      break;
    case GoProProtocol::Status::ENCODING_ACTIVE:
      if (valueLen == 1)
        encodingActive_ = (value[0] != 0);
      break;
    case GoProProtocol::Status::ENCODING_DURATION:
    {
      uint32_t v = 0;
      for (uint8_t j = 0; j < valueLen && j < 4; ++j)
        v = (v << 8) | value[j];
      encodingDurationSeconds_ = v;
      break;
    }
    case GoProProtocol::Status::SD_REMAINING:
    {
      uint32_t v = 0;
      for (uint8_t j = 0; j < valueLen && j < 4; ++j)
        v = (v << 8) | value[j];
      sdRemaining_ = v;
      break;
    }
    case GoProProtocol::Status::SD_CAPACITY:
    {
      uint32_t v = 0;
      for (uint8_t j = 0; j < valueLen && j < 4; ++j)
        v = (v << 8) | value[j];
      sdCapacity_ = v;
      break;
    }
    case GoProProtocol::Status::REMAINING_VIDEO_TIME_1:
      break;
    case GoProProtocol::Status::REMAINING_VIDEO_TIME_2:
      if (valueLen == 4)
        remainingVideoSeconds_ = (uint32_t)value[0] << 24 | (uint32_t)value[1] << 16 |
                                 (uint32_t)value[2] << 8 | (uint32_t)value[3];
      break;
    case GoProProtocol::Status::BATTERY_BARS:
      if (valueLen >= 1)
        batteryBars_ = value[0];
      break;
    case GoProProtocol::Status::SYSTEM_BUSY:
      if (valueLen == 1)
        systemBusy_ = (value[0] != 0);
      break;
    case GoProProtocol::Status::CURRENT_PRESET_ID:
      if (valueLen >= 1 && valueLen <= 4)
      {
        uint32_t v = 0;
        for (uint8_t j = 0; j < valueLen; ++j)
          v = (v << 8) | value[j];
        currentPresetId_ = v;
      }
      break;
    default:
      break;
    }
  }
}

void Camera::onQuerySettingCapabilitiesResponse(uint8_t *data, size_t length)
{
  if (!data || length < 2)
    return;

  if (capabilitiesQueryCount_ == 0)
    return;

  const uint8_t settingId = capabilitiesQueryIds_[capabilitiesQueryHead_];
  capabilitiesQueryHead_ = (capabilitiesQueryHead_ + 1) % CAPABILITIES_QUERY_QUEUE_SIZE;
  --capabilitiesQueryCount_;
  SettingCapabilities& capabilities = capabilities_[settingId];
  if (data[1] != GoProProtocol::Value::SUCCESS)
  {
    capabilities.count = 0;
    capabilities.valid = false;
    capabilities.revision++;
    return;
  }

  TlvReader reader(data + 2, length - 2);
  uint8_t capabilityId;
  uint8_t valueLen;
  const uint8_t *value;
  capabilities.count = 0;

  while (reader.read(capabilityId, value, valueLen))
  {
    if (!value || valueLen == 0||valueLen > 1){
      SerialDebug.printf("Value length greater than 1, skipping (capabilityId=%u, valueLen=%u)\n", capabilityId, valueLen);
      continue;
    }
      
      
    if (capabilities.count < MAX_SETTING_CAPABILITIES)
    {

      SerialDebug.printf("Value  (capabilityId = %u, value = %u, valueLen=%u)\n", capabilityId, *value, valueLen);

      capabilities.values[capabilities.count] = *value;
      capabilities.count++;
  
    }else{
      SerialDebug.printf("Exceeded max setting capabilities\n");
    }
  }

  capabilities.valid = true;
  capabilities.revision++;

}

void Camera::onQueryResponse(uint8_t *data, size_t length)
{
  if (!data || length < 2)
  {
    SerialDebug.printf("Query response too short\n");
    return;
  }

  // NotifyPresetStatus (F5/F2) — slim decoder, no settings stored.
  // static avoids large PresetStatus on BLE-task stack.
  if (data[0] == GoProProtocol::Proto::PRESET_STATUS_FEATURE &&
      data[1] == GoProProtocol::Proto::GET_PRESET_STATUS_RESPONSE)
  {
    static ProtoBuff::PresetStatus status;
    if (!ProtoBuff::decodePresetStatus(data, length, status))
    {
      SerialDebug.printf("Failed to decode preset status\n");
      return;
    }
    applyPresetStatus(status);
    return;
  }

  const uint8_t queryId = data[0];
  const uint8_t status = data[1];

  SerialDebug.printf("Query ID: 0x%02X  Status: 0x%02X (%s)\n",
                     queryId, status,
                     status == GoProProtocol::Value::SUCCESS ? "SUCCESS" : "ERROR");

  if (status != GoProProtocol::Value::SUCCESS)
  {
    if (queryId == GoProProtocol::Command::GET_SETTING_CAPABILITIES)
      onQuerySettingCapabilitiesResponse(data, length);
    return;
  }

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
