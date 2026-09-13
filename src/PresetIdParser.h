#pragma once
#include <stddef.h>
#include <stdint.h>

class PresetIdParser
{
public:
    static constexpr uint8_t MAX_PRESETS = 32;

    void clear();
    bool parse(const uint8_t* data, size_t length);

    uint8_t count() const { return count_; }
    uint32_t id(uint8_t index) const { return index < count_ ? ids_[index] : 0; }

private:
    bool parseGroup(const uint8_t* data, size_t length);
    bool parsePreset(const uint8_t* data, size_t length);
    bool addId(uint32_t id);

    uint32_t ids_[MAX_PRESETS] = {};
    uint8_t count_ = 0;
};
