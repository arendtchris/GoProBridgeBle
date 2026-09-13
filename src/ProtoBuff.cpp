#include "ProtoBuff.h"

#include "protobuf/generated/preset_status.pb.h"

extern "C" {
#include <pb_decode.h>
}

namespace
{
static constexpr ProtoBuff::Message kMessages[] = {
    {
        0xF5, // Preset Status feature
        0xF2, // NotifyPresetStatus / Get Preset Status response
        ProtoBuff::Action::GetAvailablePresets,
    },
};

static constexpr size_t kMessageCount = sizeof(kMessages) / sizeof(kMessages[0]);
}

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

bool ProtoBuff::decodePresetStatus(const uint8_t* data, size_t length,
                                   PresetStatus& out)
{
  if (!data || length < 2 ||
      data[0] != 0xF5 || data[1] != 0xF2)
    return false;

  // Keep the generated nanopb structure off the constrained ESP32-C3 task stack.
  static open_gopro_NotifyPresetStatus decoded;
  decoded = open_gopro_NotifyPresetStatus_init_zero;

  pb_istream_t stream = pb_istream_from_buffer(data + 2, length - 2);
  if (!pb_decode(&stream, &open_gopro_NotifyPresetStatus_msg, &decoded))
    return false;

  out.clear();

  const uint8_t groupCount = static_cast<uint8_t>(
      decoded.preset_group_array_count > MAX_PRESET_GROUPS
          ? MAX_PRESET_GROUPS
          : decoded.preset_group_array_count);
  out.groupCount = groupCount;

  for (uint8_t groupIndex = 0; groupIndex < groupCount; ++groupIndex)
  {
    const open_gopro_PresetGroup& srcGroup = decoded.preset_group_array[groupIndex];
    PresetGroup& dstGroup = out.groups[groupIndex];

    if (srcGroup.has_id)
      dstGroup.id = static_cast<int32_t>(srcGroup.id);
    if (srcGroup.has_icon)
      dstGroup.icon = static_cast<int32_t>(srcGroup.icon);
    if (srcGroup.has_can_add_preset)
      dstGroup.canAddPreset = srcGroup.can_add_preset;
    if (srcGroup.has_active_preset_id)
      dstGroup.activePresetId = srcGroup.active_preset_id;
    if (srcGroup.has_custom_name)
      dstGroup.customName = srcGroup.custom_name;

    const uint8_t modeCount = static_cast<uint8_t>(
        srcGroup.mode_array_count > sizeof(dstGroup.modes) / sizeof(dstGroup.modes[0])
            ? sizeof(dstGroup.modes) / sizeof(dstGroup.modes[0])
            : srcGroup.mode_array_count);
    dstGroup.modeCount = modeCount;
    for (uint8_t modeIndex = 0; modeIndex < modeCount; ++modeIndex)
      dstGroup.modes[modeIndex] = static_cast<int32_t>(srcGroup.mode_array[modeIndex]);

    const uint8_t presetCount = static_cast<uint8_t>(
        srcGroup.preset_array_count > MAX_PRESETS_PER_GROUP
            ? MAX_PRESETS_PER_GROUP
            : srcGroup.preset_array_count);
    dstGroup.presetCount = presetCount;

    for (uint8_t presetIndex = 0; presetIndex < presetCount; ++presetIndex)
    {
      const open_gopro_Preset& srcPreset = srcGroup.preset_array[presetIndex];
      Preset& dstPreset = dstGroup.presets[presetIndex];

      if (srcPreset.has_id)
        dstPreset.id = srcPreset.id;
      if (srcPreset.has_mode)
        dstPreset.mode = static_cast<int32_t>(srcPreset.mode);
      if (srcPreset.has_title_id)
        dstPreset.titleId = static_cast<int32_t>(srcPreset.title_id);
      if (srcPreset.has_title_number)
        dstPreset.titleNumber = srcPreset.title_number;
      if (srcPreset.has_user_defined)
        dstPreset.userDefined = srcPreset.user_defined;
      if (srcPreset.has_icon)
        dstPreset.icon = static_cast<int32_t>(srcPreset.icon);
      if (srcPreset.has_is_modified)
        dstPreset.modified = srcPreset.is_modified;
      if (srcPreset.has_is_fixed)
        dstPreset.fixed = srcPreset.is_fixed;
      if (srcPreset.has_is_visible)
        dstPreset.visible = srcPreset.is_visible;
      if (srcPreset.has_custom_name)
        dstPreset.customName = srcPreset.custom_name;

      const uint8_t settingCount = static_cast<uint8_t>(
          srcPreset.setting_array_count > MAX_SETTINGS_PER_PRESET
              ? MAX_SETTINGS_PER_PRESET
              : srcPreset.setting_array_count);
      dstPreset.settingCount = settingCount;

      for (uint8_t settingIndex = 0; settingIndex < settingCount; ++settingIndex)
      {
        const open_gopro_PresetSetting& srcSetting = srcPreset.setting_array[settingIndex];
        PresetSetting& dstSetting = dstPreset.settings[settingIndex];

        if (srcSetting.has_id)
          dstSetting.id = srcSetting.id;
        if (srcSetting.has_value)
          dstSetting.value = srcSetting.value;
        if (srcSetting.has_is_caption)
          dstSetting.isCaption = srcSetting.is_caption;
      }
    }
  }

  return true;
}
