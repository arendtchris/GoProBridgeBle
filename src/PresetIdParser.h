#pragma once

#include <stddef.h>
#include <stdint.h>

/**
 * Extracts only preset IDs from an Open GoPro F5/F2 Get Available Presets
 * protobuf response.
 *
 * The parser deliberately does not decode or store preset settings, names,
 * icons, modes, etc. This keeps the first firmware integration small and
 * avoids allocating the complete preset tree.
 */
class PresetIdParser {
public:
  static constexpr size_t MAX_IDS = 32;

  void clear();
  bool parse(const uint8_t* data, size_t length);

  size_t count() const { return count_; }
  uint32_t getId(size_t index) const;

private:
  bool parseGroup(const uint8_t* data, size_t length);
  bool parsePreset(const uint8_t* data, size_t length);
  bool readVarint(const uint8_t* data, size_t length, size_t& pos, uint64_t& value) const;
  bool readField(const uint8_t* data, size_t length, size_t& pos,
                 uint32_t& field, uint8_t& wire,
                 uint64_t& value, const uint8_t*& bytes, size_t& bytesLen) const;
  bool skipField(const uint8_t* data, size_t length, size_t& pos, uint8_t wire) const;
  void addId(uint32_t id);

  uint32_t ids_[MAX_IDS] = {};
  size_t count_ = 0;
};
