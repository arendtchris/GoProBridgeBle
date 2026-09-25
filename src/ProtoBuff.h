#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string>

/**
 * Lightweight GoPro NotifyPresetStatus decoder (no nanopb).
 *
 * Wire header: F5 F2 followed by protobuf NotifyPresetStatus.
 * Only fields needed for load + OSD + USER modes are decoded;
 * unknown fields are skipped.
 */
class ProtoBuff
{
public:
  static constexpr uint8_t MAX_PRESET_GROUPS = 4;
  static constexpr uint8_t MAX_PRESETS_PER_GROUP = 16;
  static constexpr uint8_t MAX_SETTINGS_PER_PRESET = 8;
  static constexpr uint8_t MAX_MODES_PER_GROUP = 16;
  static constexpr size_t MAX_NAME_LEN = 23; // + NUL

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
    int32_t modes[MAX_MODES_PER_GROUP] = {};

    uint8_t presetCount = 0;
    Preset presets[MAX_PRESETS_PER_GROUP];
  };

  struct PresetStatus
  {
    uint8_t groupCount = 0;
    PresetGroup groups[MAX_PRESET_GROUPS];

    void clear();
  };

  enum class Action : uint8_t
  {
    None = 0,
    GetAvailablePresets,
  };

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

  /**
   * Decode F5/F2 NotifyPresetStatus into out.
   * Returns true if at least one group with at least one preset was found.
   */
  static bool decodePresetStatus(const uint8_t* data, size_t length,
                                 PresetStatus& out);
};
