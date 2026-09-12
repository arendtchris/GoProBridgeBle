#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string>

class ProtoBuff
{
public:
  static constexpr uint8_t MAX_PRESET_GROUPS = 4;
  static constexpr uint8_t MAX_PRESETS_PER_GROUP = 8;
  static constexpr uint8_t MAX_SETTINGS_PER_PRESET = 8;

  // Application-facing data model. The generated nanopb structures never
  // leave ProtoBuff; this keeps protobuf/nanopb details out of Camera.
  struct PresetSetting
  {
    int32_t id = 0;
    int32_t value = 0;
    bool isCaption = false;
  };

  struct Preset
  {
    int32_t id = 0;
    int32_t mode = 0;
    int32_t titleId = -1;
    int32_t titleNumber = 0;
    int32_t icon = 0;
    bool userDefined = false;
    bool modified = false;
    bool fixed = false;
    bool visible = true;
    std::string customName;

    uint8_t settingCount = 0;
    PresetSetting settings[MAX_SETTINGS_PER_PRESET];
  };

  struct PresetGroup
  {
    int32_t id = 0;
    int32_t icon = 0;
    bool canAddPreset = false;
    int32_t activePresetId = 0;
    std::string customName;

    uint8_t modeCount = 0;
    int32_t modes[16] = {};

    uint8_t presetCount = 0;
    Preset presets[MAX_PRESETS_PER_GROUP];
  };

  struct PresetStatus
  {
    uint8_t groupCount = 0;
    PresetGroup groups[MAX_PRESET_GROUPS];

    void clear();
  };

  // The action identifies the protobuf handler that should process the
  // message. Add new handlers here as protobuf support is extended.
  enum class Action : uint8_t
  {
    None = 0,
    GetAvailablePresets,
  };

  // One entry from the GoPro protobuf Feature ID / Action ID table.
  struct Message
  {
    uint8_t featureId;
    uint8_t actionId;
    Action action;
  };

  static const Message* findMessage(uint8_t featureId, uint8_t actionId);
  static bool isProtoMessage(const Message& msg);
  static bool isProtoMessage(const uint8_t* data, size_t length);
  static Action getAction(uint8_t featureId, uint8_t actionId);

  // Decode a complete GoPro protobuf payload including its two-byte
  // Feature ID / Action ID header and translate it into application data.
  static bool decodePresetStatus(const uint8_t* data, size_t length,
                                 PresetStatus& out);
};
