#include "PresetIdParser.h"

namespace {
constexpr uint8_t kPresetFeature = 0xF5;
constexpr uint8_t kPresetStatusResponse = 0xF2;

// Liest einen Protobuf-Varint und aktualisiert die Position im Eingabepuffer.
bool readVarint(const uint8_t* data, size_t length, size_t& pos, uint64_t& value)
{
    value = 0;
    uint8_t shift = 0;
    while (pos < length && shift < 64) {
        const uint8_t byte = data[pos++];
        value |= static_cast<uint64_t>(byte & 0x7F) << shift;
        if ((byte & 0x80) == 0) {
            return true;
        }
        shift += 7;
    }
    return false;
}

// Überspringt ein unbekanntes Protobuf-Feld, sofern dessen Daten vollständig sind.
bool skipField(const uint8_t* data, size_t length, size_t& pos, uint8_t wireType)
{
    switch (wireType) {
    case 0: {
        uint64_t ignored = 0;
        return readVarint(data, length, pos, ignored);
    }
    case 1:
        if (length - pos < 8) return false;
        pos += 8;
        return true;
    case 2: {
        uint64_t size = 0;
        if (!readVarint(data, length, pos, size) || size > length - pos) return false;
        pos += static_cast<size_t>(size);
        return true;
    }
    case 5:
        if (length - pos < 4) return false;
        pos += 4;
        return true;
    default:
        return false;
    }
}

// Zerlegt den nächsten Protobuf-Schlüssel in Feldnummer und Wire-Typ.
bool readField(const uint8_t* data, size_t length, size_t& pos,
               uint32_t& fieldNumber, uint8_t& wireType)
{
    uint64_t key = 0;
    if (!readVarint(data, length, pos, key) || key > UINT32_MAX) return false;
    fieldNumber = static_cast<uint32_t>(key >> 3);
    wireType = static_cast<uint8_t>(key & 0x07);
    return fieldNumber != 0;
}
}

void PresetIdParser::clear()
{
    count_ = 0;
}

bool PresetIdParser::parse(const uint8_t* data, size_t length)
{
    clear();
    if (data == nullptr || length < 2 || data[0] != kPresetFeature || data[1] != kPresetStatusResponse) {
        return false;
    }

    size_t pos = 2;
    while (pos < length) {
        const size_t fieldStart = pos;
        uint32_t fieldNumber = 0;
        uint8_t wireType = 0;
        if (!readField(data, length, pos, fieldNumber, wireType)) return false;

        if (fieldNumber == 1 && wireType == 2) {
            uint64_t size = 0;
            if (!readVarint(data, length, pos, size) || size > length - pos) return false;
            if (!parseGroup(data + pos, static_cast<size_t>(size))) return false;
            pos += static_cast<size_t>(size);
        } else {
            pos = fieldStart;
            if (!readField(data, length, pos, fieldNumber, wireType) ||
                !skipField(data, length, pos, wireType)) {
                return false;
            }
        }
    }

    return count_ > 0;
}

bool PresetIdParser::parseGroup(const uint8_t* data, size_t length)
{
    size_t pos = 0;
    while (pos < length) {
        const size_t fieldStart = pos;
        uint32_t fieldNumber = 0;
        uint8_t wireType = 0;
        if (!readField(data, length, pos, fieldNumber, wireType)) return false;

        if (fieldNumber == 2 && wireType == 2) {
            uint64_t size = 0;
            if (!readVarint(data, length, pos, size) || size > length - pos) return false;
            if (!parsePreset(data + pos, static_cast<size_t>(size))) return false;
            pos += static_cast<size_t>(size);
        } else {
            pos = fieldStart;
            if (!readField(data, length, pos, fieldNumber, wireType) ||
                !skipField(data, length, pos, wireType)) {
                return false;
            }
        }
    }
    return true;
}

bool PresetIdParser::parsePreset(const uint8_t* data, size_t length)
{
    size_t pos = 0;
    while (pos < length) {
        const size_t fieldStart = pos;
        uint32_t fieldNumber = 0;
        uint8_t wireType = 0;
        if (!readField(data, length, pos, fieldNumber, wireType)) return false;

        if (fieldNumber == 1 && wireType == 0) {
            uint64_t value = 0;
            if (!readVarint(data, length, pos, value) || value > UINT32_MAX) return false;
            return addId(static_cast<uint32_t>(value));
        }

        pos = fieldStart;
        if (!readField(data, length, pos, fieldNumber, wireType) ||
            !skipField(data, length, pos, wireType)) {
            return false;
        }
    }
    return true;
}

bool PresetIdParser::addId(uint32_t id)
{
    for (uint8_t i = 0; i < count_; ++i) {
        if (ids_[i] == id) return true;
    }
    if (count_ >= MAX_PRESETS) return false;
    ids_[count_++] = id;
    return true;
}
