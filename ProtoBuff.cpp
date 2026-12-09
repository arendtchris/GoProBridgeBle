#include "ProtoBuff.h"

#include <cstdio>

namespace
{
static constexpr ProtoBuff::Message kMessages[] = {
    {0xF5, 0xF2, ProtoBuff::Action::GetAvailablePresets},
};
static constexpr size_t kMessageCount = sizeof(kMessages) / sizeof(kMessages[0]);

// Liest einen Protobuf-Varint und rückt `pos` bis hinter den Wert vor.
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

// Überspringt ein Feld anhand seines Protobuf-Wire-Typs mit Längenkontrolle.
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

// Dekodiert Feldnummer und Wire-Typ aus dem nächsten Protobuf-Schlüssel.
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

// Liest ein längenkodiertes Feld und liefert Zeiger sowie Nutzdatenlänge.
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

// Kopiert einen Namen begrenzt in den Zielpuffer und terminiert ihn mit NUL.
void copyName(char* dest, size_t destMax, const uint8_t* src, size_t srcLen)
{
  if (!dest || destMax == 0)
    return;
  size_t n = srcLen;
  if (n >= destMax)
    n = destMax - 1;
  if (n && src)
    memcpy(dest, src, n);
  dest[n] = '\0';
}

// Dekodiert die gespeicherten Metadaten eines Presets und überspringt übrige Felder.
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
        out.titleNumber = static_cast<int32_t>(v);
        break;
      case 5:
        out.userDefined = (v != 0);
        break;
      default:
        break;
      }
    }
    else if (wireType == 2 && fieldNumber == 7)
    {
      // setting_array — skip entirely (RAM)
      if (!skipField(data, length, pos, wireType))
        return false;
    }
    else if (wireType == 2 && (fieldNumber == 11 || fieldNumber == 12))
    {
      const uint8_t* ptr = nullptr;
      size_t len = 0;
      if (!readLengthDelimited(data, length, pos, ptr, len))
        return false;
      copyName(out.customName, sizeof(out.customName), ptr, len);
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

// Dekodiert eine Preset-Gruppe und übernimmt höchstens die unterstützte Preset-Anzahl.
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
      if (fieldNumber == 1)
        out.id = static_cast<int32_t>(v);
      // other group fields skipped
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

struct TitleEntry
{
  int32_t id;
  const char* label;
};

// Common EnumPresetTitle values (Open GoPro preset_status.proto).
// Full table is 100+; extend as needed for OSD.
static const TitleEntry kTitles[] = {
    {0, "ACTIVITY"},
    {1, "STANDARD"},
    {2, "CINEMATIC"},
    {3, "PHOTO"},
    {4, "LIVEBURST"},
    {5, "BURST"},
    {6, "NIGHT"},
    {7, "TIMEWARP"},
    {8, "TIMELAPSE"},
    {9, "NIGHTLAPSE"},
    {10, "VIDEO"},
    {11, "SLOMO"},
    {13, "PHOTO2"},
    {14, "PANO"},
    {16, "TIMEWARP2"},
    {18, "CUSTOM"},
    {45, "FPV"},
    {46, "HDR"},
    {58, "BASIC"},
    {59, "ULTRASLO"},
    {76, "STARTRAIL"},
    {77, "LIGHTPAINT"},
    {78, "LIGHTTRAIL"},
    {79, "FULLFRAME"},
    {94, nullptr}, // USER_DEFINED_CUSTOM_NAME → customName
};

} // namespace

void ProtoBuff::PresetStatus::clear()
{
  groupCount = 0;
  for (uint8_t i = 0; i < MAX_PRESET_GROUPS; ++i)
    groups[i] = PresetGroup{};
}

uint8_t ProtoBuff::PresetStatus::flatten(FlatPreset* out, uint8_t outMax) const
{
  if (!out || outMax == 0)
    return 0;
  uint8_t n = 0;
  for (uint8_t g = 0; g < groupCount && n < outMax; ++g)
  {
    const PresetGroup& group = groups[g];
    for (uint8_t p = 0; p < group.presetCount && n < outMax; ++p)
    {
      const Preset& src = group.presets[p];
      FlatPreset& dst = out[n++];
      dst.id = src.id;
      dst.groupId = group.id;
      dst.mode = src.mode;
      dst.titleId = src.titleId;
      dst.titleNumber = src.titleNumber;
      dst.userDefined = src.userDefined;
      memcpy(dst.customName, src.customName, sizeof(dst.customName));
    }
  }
  return n;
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

const char* ProtoBuff::titleLabel(int32_t titleId, const char* customName,
                                  char* buf, size_t bufLen)
{
  // 94 = PRESET_TITLE_USER_DEFINED_CUSTOM_NAME
  if (titleId == 94 && customName && customName[0] != '\0')
    return customName;

  for (size_t i = 0; i < sizeof(kTitles) / sizeof(kTitles[0]); ++i)
  {
    if (kTitles[i].id == titleId && kTitles[i].label)
      return kTitles[i].label;
  }

  if (buf && bufLen >= 8)
  {
    std::snprintf(buf, bufLen, "P%d", static_cast<int>(titleId));
    return buf;
  }
  return "?";
}
