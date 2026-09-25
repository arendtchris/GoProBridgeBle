#include "ProtoBuff.h"

namespace
{
static constexpr ProtoBuff::Message kMessages[] = {
    {0xF5, 0xF2, ProtoBuff::Action::GetAvailablePresets},
};
static constexpr size_t kMessageCount = sizeof(kMessages) / sizeof(kMessages[0]);

bool readVarint(const uint8_t* data, size_t length, size_t& pos, uint64_t& value)
{
  value = 0;
  uint8_t shift = 0;
  while (pos < length && shift < 64)
  {
    const uint8_t byte = data[pos++];
    value |= static_cast<uint64_t>(byte & 0x7F) << shift;
    if ((byte & 0x80) == 0)
      return true;
    shift += 7;
  }
  return false;
}

bool skipField(const uint8_t* data, size_t length, size_t& pos, uint8_t wireType)
{
  switch (wireType)
  {
  case 0:
  {
    uint64_t ignored = 0;
    return readVarint(data, length, pos, ignored);
  }
  case 1:
    if (length - pos < 8)
      return false;
    pos += 8;
    return true;
  case 2:
  {
    uint64_t size = 0;
    if (!readVarint(data, length, pos, size) || size > length - pos)
      return false;
    pos += static_cast<size_t>(size);
    return true;
  }
  case 5:
    if (length - pos < 4)
      return false;
    pos += 4;
    return true;
  default:
    return false;
  }
}

bool readField(const uint8_t* data, size_t length, size_t& pos,
               uint32_t& fieldNumber, uint8_t& wireType)
{
  uint64_t key = 0;
  if (!readVarint(data, length, pos, key) || key > UINT32_MAX)
    return false;
  fieldNumber = static_cast<uint32_t>(key >> 3);
  wireType = static_cast<uint8_t>(key & 0x07);
  return fieldNumber != 0;
}

bool readLengthDelimited(const uint8_t* data, size_t length, size_t& pos,
                         const uint8_t*& outPtr, size_t& outLen)
{
  uint64_t size = 0;
  if (!readVarint(data, length, pos, size) || size > length - pos)
    return false;
  outPtr = data + pos;
  outLen = static_cast<size_t>(size);
  pos += outLen;
  return true;
}

bool readString(const uint8_t* data, size_t length, size_t& pos, std::string& out)
{
  const uint8_t* ptr = nullptr;
  size_t len = 0;
  if (!readLengthDelimited(data, length, pos, ptr, len))
    return false;
  out.assign(reinterpret_cast<const char*>(ptr), len);
  return true;
}

bool parseSetting(const uint8_t* data, size_t length, ProtoBuff::PresetSetting& out)
{
  size_t pos = 0;
  while (pos < length)
  {
    const size_t fieldStart = pos;
    uint32_t fieldNumber = 0;
    uint8_t wireType = 0;
    if (!readField(data, length, pos, fieldNumber, wireType))
      return false;

    if (wireType == 0)
    {
      uint64_t v = 0;
      if (!readVarint(data, length, pos, v))
        return false;
      switch (fieldNumber)
      {
      case 1:
        out.id = static_cast<int32_t>(v);
        break;
      case 2:
        out.value = static_cast<int32_t>(v);
        break;
      case 3:
        out.isCaption = (v != 0);
        break;
      default:
        break;
      }
    }
    else
    {
      pos = fieldStart;
      if (!readField(data, length, pos, fieldNumber, wireType) ||
          !skipField(data, length, pos, wireType))
        return false;
    }
  }
  return true;
}

bool parsePreset(const uint8_t* data, size_t length, ProtoBuff::Preset& out)
{
  size_t pos = 0;
  while (pos < length)
  {
    const size_t fieldStart = pos;
    uint32_t fieldNumber = 0;
    uint8_t wireType = 0;
    if (!readField(data, length, pos, fieldNumber, wireType))
      return false;

    if (wireType == 0)
    {
      uint64_t v = 0;
      if (!readVarint(data, length, pos, v))
        return false;
      switch (fieldNumber)
      {
      case 1:
        out.id = static_cast<int32_t>(v);
        break;
      case 2:
        out.mode = static_cast<int32_t>(v);
        break;
      case 3:
        out.titleId = static_cast<int32_t>(v);
        break;
      case 4:
        out.userDefined = (v != 0);
        break;
      case 5:
        out.icon = static_cast<int32_t>(v);
        break;
      case 6:
        out.titleNumber = static_cast<int32_t>(v);
        break;
      case 8:
        out.modified = (v != 0);
        break;
      case 9:
        out.fixed = (v != 0);
        break;
      case 10:
        out.visible = (v != 0);
        break;
      default:
        break;
      }
    }
    else if (wireType == 2 && fieldNumber == 7)
    {
      const uint8_t* sub = nullptr;
      size_t subLen = 0;
      if (!readLengthDelimited(data, length, pos, sub, subLen))
        return false;
      if (out.settingCount < ProtoBuff::MAX_SETTINGS_PER_PRESET)
      {
        ProtoBuff::PresetSetting setting;
        if (!parseSetting(sub, subLen, setting))
          return false;
        out.settings[out.settingCount++] = setting;
      }
    }
    else if (wireType == 2 && (fieldNumber == 11 || fieldNumber == 12))
    {
      if (!readString(data, length, pos, out.customName))
        return false;
    }
    else
    {
      pos = fieldStart;
      if (!readField(data, length, pos, fieldNumber, wireType) ||
          !skipField(data, length, pos, wireType))
        return false;
    }
  }
  return true;
}

bool parseGroup(const uint8_t* data, size_t length, ProtoBuff::PresetGroup& out)
{
  size_t pos = 0;
  while (pos < length)
  {
    const size_t fieldStart = pos;
    uint32_t fieldNumber = 0;
    uint8_t wireType = 0;
    if (!readField(data, length, pos, fieldNumber, wireType))
      return false;

    if (wireType == 0)
    {
      uint64_t v = 0;
      if (!readVarint(data, length, pos, v))
        return false;
      switch (fieldNumber)
      {
      case 1:
        out.id = static_cast<int32_t>(v);
        break;
      case 3:
        out.canAddPreset = (v != 0);
        break;
      case 4:
        out.icon = static_cast<int32_t>(v);
        break;
      case 5:
        if (out.modeCount < ProtoBuff::MAX_MODES_PER_GROUP)
          out.modes[out.modeCount++] = static_cast<int32_t>(v);
        break;
      case 6:
        out.activePresetId = static_cast<int32_t>(v);
        break;
      default:
        break;
      }
    }
    else if (wireType == 2 && fieldNumber == 2)
    {
      const uint8_t* sub = nullptr;
      size_t subLen = 0;
      if (!readLengthDelimited(data, length, pos, sub, subLen))
        return false;
      if (out.presetCount < ProtoBuff::MAX_PRESETS_PER_GROUP)
      {
        ProtoBuff::Preset preset;
        if (!parsePreset(sub, subLen, preset))
          return false;
        out.presets[out.presetCount++] = preset;
      }
    }
    else if (wireType == 2 && fieldNumber == 5)
    {
      const uint8_t* sub = nullptr;
      size_t subLen = 0;
      if (!readLengthDelimited(data, length, pos, sub, subLen))
        return false;
      size_t sp = 0;
      while (sp < subLen && out.modeCount < ProtoBuff::MAX_MODES_PER_GROUP)
      {
        uint64_t v = 0;
        if (!readVarint(sub, subLen, sp, v))
          break;
        out.modes[out.modeCount++] = static_cast<int32_t>(v);
      }
    }
    else if (wireType == 2 && fieldNumber == 7)
    {
      if (!readString(data, length, pos, out.customName))
        return false;
    }
    else
    {
      pos = fieldStart;
      if (!readField(data, length, pos, fieldNumber, wireType) ||
          !skipField(data, length, pos, wireType))
        return false;
    }
  }
  return true;
}

} // namespace

void ProtoBuff::PresetStatus::clear()
{
  groupCount = 0;
  for (uint8_t i = 0; i < MAX_PRESET_GROUPS; ++i)
    groups[i] = PresetGroup{};
}

const ProtoBuff::Message* ProtoBuff::findMessage(uint8_t featureId, uint8_t actionId)
{
  for (size_t i = 0; i < kMessageCount; ++i)
  {
    if (kMessages[i].featureId == featureId && kMessages[i].actionId == actionId)
      return &kMessages[i];
  }
  return nullptr;
}

bool ProtoBuff::isProtoMessage(const Message& msg)
{
  return findMessage(msg.featureId, msg.actionId) != nullptr;
}

bool ProtoBuff::isProtoMessage(const uint8_t* data, size_t length)
{
  if (!data || length < 2)
    return false;
  return findMessage(data[0], data[1]) != nullptr;
}

ProtoBuff::Action ProtoBuff::getAction(uint8_t featureId, uint8_t actionId)
{
  const Message* msg = findMessage(featureId, actionId);
  return msg ? msg->action : Action::None;
}

bool ProtoBuff::decodePresetStatus(const uint8_t* data, size_t length, PresetStatus& out)
{
  out.clear();
  if (!data || length < 2 || data[0] != 0xF5 || data[1] != 0xF2)
    return false;

  size_t pos = 2;
  while (pos < length)
  {
    uint32_t fieldNumber = 0;
    uint8_t wireType = 0;
    if (!readField(data, length, pos, fieldNumber, wireType))
      return false;

    if (fieldNumber == 1 && wireType == 2)
    {
      const uint8_t* sub = nullptr;
      size_t subLen = 0;
      if (!readLengthDelimited(data, length, pos, sub, subLen))
        return false;

      if (out.groupCount < MAX_PRESET_GROUPS)
      {
        PresetGroup group;
        if (!parseGroup(sub, subLen, group))
          return false;
        out.groups[out.groupCount++] = group;
      }
    }
    else
    {
      if (!skipField(data, length, pos, wireType))
        return false;
    }
  }

  unsigned presets = 0;
  for (uint8_t i = 0; i < out.groupCount; ++i)
    presets += out.groups[i].presetCount;
  return out.groupCount > 0 && presets > 0;
}
