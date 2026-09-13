#include "PresetIdParser.h"

namespace
{
constexpr uint8_t kPresetFeature = 0xF5;
constexpr uint8_t kPresetStatusResponse = 0xF2;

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

bool skipField(const uint8_t* data, size_t length, size_t& pos, uint8_t wire)
{
  switch (wire)
  {
  case 0:
  {
    uint64_t ignored = 0;
    return readVarint(data, length, pos, ignored);
  }
  case 1:
    if (pos + 8 > length)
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
    if (pos + 4 > length)
      return false;
    pos += 4;
    return true;
  default:
    return false;
  }
}

bool readField(const uint8_t* data, size_t length, size_t& pos,
               uint32_t& field, uint8_t& wire,
               uint64_t& value, const uint8_t*& bytes, size_t& bytesLength)
{
  if (pos >= length)
    return false;

  uint64_t key = 0;
  if (!readVarint(data, length, pos, key) || key == 0)
    return false;

  field = static_cast<uint32_t>(key >> 3);
  wire = static_cast<uint8_t>(key & 0x07);
  value = 0;
  bytes = nullptr;
  bytesLength = 0;

  if (wire == 0)
    return readVarint(data, length, pos, value);

  if (wire == 2)
  {
    uint64_t size = 0;
    if (!readVarint(data, length, pos, size) || size > length - pos)
      return false;
    bytes = data + pos;
    bytesLength = static_cast<size_t>(size);
    pos += bytesLength;
    return true;
  }

  return skipField(data, length, pos, wire);
}
} // namespace

void PresetIdParser::clear()
{
  count_ = 0;
}

bool PresetIdParser::addId(uint32_t id)
{
  for (uint8_t i = 0; i < count_; ++i)
    if (ids_[i] == id)
      return true;

  if (count_ >= MAX_PRESETS)
    return false;

  ids_[count_++] = id;
  return true;
}

bool PresetIdParser::parsePreset(const uint8_t* data, size_t length)
{
  size_t pos = 0;
  while (pos < length)
  {
    uint32_t field = 0;
    uint8_t wire = 0;
    uint64_t value = 0;
    const uint8_t* bytes = nullptr;
    size_t bytesLength = 0;

    if (!readField(data, length, pos, field, wire, value, bytes, bytesLength))
      return false;

    if (field == 1 && wire == 0 && !addId(static_cast<uint32_t>(value)))
      return false;
  }

  return true;
}

bool PresetIdParser::parseGroup(const uint8_t* data, size_t length)
{
  size_t pos = 0;
  while (pos < length)
  {
    uint32_t field = 0;
    uint8_t wire = 0;
    uint64_t value = 0;
    const uint8_t* bytes = nullptr;
    size_t bytesLength = 0;

    if (!readField(data, length, pos, field, wire, value, bytes, bytesLength))
      return false;

    if (field == 2 && wire == 2 && bytes && !parsePreset(bytes, bytesLength))
      return false;
  }

  return true;
}

bool PresetIdParser::parse(const uint8_t* data, size_t length)
{
  clear();
  if (!data || length < 2 || data[0] != kPresetFeature || data[1] != kPresetStatusResponse)
    return false;

  size_t pos = 2;
  while (pos < length)
  {
    uint32_t field = 0;
    uint8_t wire = 0;
    uint64_t value = 0;
    const uint8_t* bytes = nullptr;
    size_t bytesLength = 0;

    if (!readField(data, length, pos, field, wire, value, bytes, bytesLength))
      return false;

    if (field == 1 && wire == 2 && bytes && !parseGroup(bytes, bytesLength))
      return false;
  }

  return true;
}
