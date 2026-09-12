#include "PresetIdParser.h"

#include "GoProProtocol.h"

void PresetIdParser::clear() {
  count_ = 0;
  for (size_t i = 0; i < MAX_IDS; ++i) ids_[i] = 0;
}

bool PresetIdParser::readVarint(const uint8_t* data, size_t length,
                                size_t& pos, uint64_t& value) const {
  value = 0;
  uint8_t shift = 0;

  while (pos < length && shift < 64) {
    const uint8_t b = data[pos++];
    value |= (uint64_t)(b & 0x7F) << shift;
    if ((b & 0x80) == 0) return true;
    shift += 7;
  }

  return false;
}

bool PresetIdParser::skipField(const uint8_t* data, size_t length,
                               size_t& pos, uint8_t wire) const {
  switch (wire) {
    case 0: {
      uint64_t ignored = 0;
      return readVarint(data, length, pos, ignored);
    }
    case 1:
      if (pos + 8 > length) return false;
      pos += 8;
      return true;
    case 2: {
      uint64_t n = 0;
      if (!readVarint(data, length, pos, n) || n > length - pos) return false;
      pos += (size_t)n;
      return true;
    }
    case 5:
      if (pos + 4 > length) return false;
      pos += 4;
      return true;
    default:
      return false;
  }
}

bool PresetIdParser::readField(const uint8_t* data, size_t length, size_t& pos,
                               uint32_t& field, uint8_t& wire,
                               uint64_t& value, const uint8_t*& bytes,
                               size_t& bytesLen) const {
  if (pos >= length) return false;

  uint64_t key = 0;
  if (!readVarint(data, length, pos, key)) return false;

  field = (uint32_t)(key >> 3);
  wire = (uint8_t)(key & 0x07);
  value = 0;
  bytes = nullptr;
  bytesLen = 0;

  switch (wire) {
    case 0:
      return readVarint(data, length, pos, value);
    case 1:
      return skipField(data, length, pos, wire);
    case 2: {
      uint64_t n = 0;
      if (!readVarint(data, length, pos, n) || n > length - pos) return false;
      bytes = data + pos;
      bytesLen = (size_t)n;
      pos += bytesLen;
      return true;
    }
    case 5:
      return skipField(data, length, pos, wire);
    default:
      return false;
  }
}

void PresetIdParser::addId(uint32_t id) {
  if (count_ >= MAX_IDS) return;
  ids_[count_++] = id;
}

bool PresetIdParser::parsePreset(const uint8_t* data, size_t length) {
  size_t pos = 0;

  while (pos < length) {
    uint32_t field = 0;
    uint8_t wire = 0;
    uint64_t value = 0;
    const uint8_t* bytes = nullptr;
    size_t bytesLen = 0;

    if (!readField(data, length, pos, field, wire, value, bytes, bytesLen)) return false;

    // Preset.id = 1 (varint). Everything else is deliberately ignored.
    if (field == 1 && wire == 0) {
      addId((uint32_t)value);
    }
  }

  return true;
}

bool PresetIdParser::parseGroup(const uint8_t* data, size_t length) {
  size_t pos = 0;

  while (pos < length) {
    uint32_t field = 0;
    uint8_t wire = 0;
    uint64_t value = 0;
    const uint8_t* bytes = nullptr;
    size_t bytesLen = 0;

    if (!readField(data, length, pos, field, wire, value, bytes, bytesLen)) return false;

    // PresetGroup.presets = 2 (repeated message).
    if (field == 2 && wire == 2 && bytes) {
      if (!parsePreset(bytes, bytesLen)) return false;
    }
  }

  return true;
}

bool PresetIdParser::parse(const uint8_t* data, size_t length) {
  clear();

  if (!data || length < 2) return false;
  if (data[0] != GoProProtocol::Proto::PRESET_STATUS_FEATURE ||
      data[1] != GoProProtocol::Proto::GET_PRESET_STATUS_RESPONSE) {
    return false;
  }

  // F5/F2 is followed by the protobuf NotifyPresetStatus message.
  size_t pos = 2;
  while (pos < length) {
    uint32_t field = 0;
    uint8_t wire = 0;
    uint64_t value = 0;
    const uint8_t* bytes = nullptr;
    size_t bytesLen = 0;

    if (!readField(data, length, pos, field, wire, value, bytes, bytesLen)) return false;

    // NotifyPresetStatus.groups = 1 (repeated PresetGroup).
    if (field == 1 && wire == 2 && bytes) {
      if (!parseGroup(bytes, bytesLen)) return false;
    }
  }

  return count_ > 0;
}

uint32_t PresetIdParser::getId(size_t index) const {
  return index < count_ ? ids_[index] : 0;
}
