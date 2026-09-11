#include "ProtoBuff.h"

#include "protobuf/generated/preset_status.pb.h"

extern "C" {
#include <pb_decode.h>
}

namespace
{
static constexpr ProtoBuff::Message kMessages[] = {
    {0xF5, 0xF2, ProtoBuff::Action::GetAvailablePresets},
};

static constexpr size_t kMessageCount = sizeof(kMessages) / sizeof(kMessages[0]);
}

void ProtoBuff::PresetStatus::clear()
{
  groupCount = 0;
  for (uint8_t i = 0; i < MAX_PRESET_GROUPS; ++i)
  {
    PresetGroup& group = groups[i];
    group.id = 0;
    group.icon = 0;
    group.canAddPreset = false;
    group.activePresetId = 0;
    group.customName.clear();
    group.modeCount = 0;
    for (size_t j = 0; j < sizeof(group.modes) / sizeof(group.modes[0]); ++j)
      group.modes[j] = 0;
    group.presetCount = 0;
    for (uint8_t p = 0; p < MAX_PRESETS_PER_GROUP; ++p)
    {
      Preset& preset = group.presets[p];
      preset.id = 0;
      preset.mode = 0;
      preset.titleId = -1;
      preset.titleNumber = 0;
      preset.icon = 0;
      preset.userDefined = false;
      preset.modified = false;
      preset.fixed = false;
      preset.visible = true;
      preset.customName.clear();
      preset.settingCount = 0;
      for (uint8_t s = 0; s < MAX_SETTINGS_PER_PRESET; ++s)
      {
        preset.settings[s].id = 0;
        preset.settings[s].value = 0;
        preset.settings[s].isCaption = false;
      }
    }
  }
}

const ProtoBuff::Message* ProtoBuff::findMessage(uint8_t featureId, uint8_t actionId)
{
  for (size_t i = 0; i < kMessageCount; ++i)
    if (kMessages[i].featureId == featureId && kMessages[i].actionId == actionId)
      return &kMessages[i];
  return nullptr;
}

bool ProtoBuff::isProtoMessage(const Message& msg)
{
  return findMessage(msg.featureId, msg.actionId) != nullptr;
}

bool ProtoBuff::isProtoMessage(const uint8_t* data, size_t length)
{
  return data && length >= 2 && findMessage(data[0], data[1]) != nullptr;
}

ProtoBuff::Action ProtoBuff::getAction(uint8_t featureId, uint8_t actionId)
{
  const Message* msg = findMessage(featureId, actionId);
  return msg ? msg->action : Action::None;
}

bool ProtoBuff::decodePresetStatus(const uint8_t* data, size_t length, PresetStatus& out)
{
  if (!data || length < 2 || data[0] != 0xF5 || data[1] != 0xF2)
    return false;

  // Keep the large generated nanopb structure out of the ESP32-C3 task stack.
  static open_gopro_NotifyPresetStatus decoded;
  decoded = open_gopro_NotifyPresetStatus_init_zero;

  pb_istream_t stream = pb_istream_from_buffer(data + 2, length - 2);
  if (!pb_decode(&stream, &open_gopro_NotifyPresetStatus_msg, &decoded))
    return false;

  out.clear();
  const uint8_t groupCount = static_cast<uint8_t>(decoded.preset_group_array_count > MAX_PRESET_GROUPS ? MAX_PRESET_GROUPS : decoded.preset_group_array_count);
  out.groupCount = groupCount;

  for (uint8_t groupIndex = 0; groupIndex < groupCount; ++groupIndex)
  {
    const open_gopro_PresetGroup& srcGroup = decoded.preset_group_array[groupIndex];
    PresetGroup& dstGroup = out.groups[groupIndex];
    if (srcGroup.has_id) dstGroup.id = srcGroup.id;
    if (srcGroup.has_icon) dstGroup.icon = srcGroup.icon;
    if (srcGroup.has_can_add_preset) dstGroup.canAddPreset = srcGroup.can_add_preset;
    if (srcGroup.has_active_preset_id) dstGroup.activePresetId = srcGroup.active_preset_id;
    if (srcGroup.has_custom_name) dstGroup.customName = srcGroup.custom_name;

    const uint8_t modeCount = static_cast<uint8_t>(srcGroup.mode_array_count > sizeof(dstGroup.modes) / sizeof(dstGroup.modes[0]) ? sizeof(dstGroup.modes) / sizeof(dstGroup.modes[0]) : srcGroup.mode_array_count);
    dstGroup.modeCount = modeCount;
    for (uint8_t m = 0; m < modeCount; ++m) dstGroup.modes[m] = srcGroup.mode_array[m];

    const uint8_t presetCount = static_cast<uint8_t>(srcGroup.preset_array_count > MAX_PRESETS_PER_GROUP ? MAX_PRESETS_PER_GROUP : srcGroup.preset_array_count);
    dstGroup.presetCount = presetCount;
    for (uint8_t p = 0; p < presetCount; ++p)
    {
      const open_gopro_Preset& srcPreset = srcGroup.preset_array[p];
      Preset& dstPreset = dstGroup.presets[p];
      if (srcPreset.has_id) dstPreset.id = srcPreset.id;
      if (srcPreset.has_mode) dstPreset.mode = srcPreset.mode;
      if (srcPreset.has_title_id) dstPreset.titleId = srcPreset.title_id;
      if (srcPreset.has_title_number) dstPreset.titleNumber = srcPreset.title_number;
      if (srcPreset.has_user_defined) dstPreset.userDefined = srcPreset.user_defined;
      if (srcPreset.has_icon) dstPreset.icon = srcPreset.icon;
      if (srcPreset.has_is_modified) dstPreset.modified = srcPreset.is_modified;
      if (srcPreset.has_is_fixed) dstPreset.fixed = srcPreset.is_fixed;
      if (srcPreset.has_is_visible) dstPreset.visible = srcPreset.is_visible;
      if (srcPreset.has_custom_name) dstPreset.customName = srcPreset.custom_name;

      const uint8_t settingCount = static_cast<uint8_t>(srcPreset.setting_array_count > MAX_SETTINGS_PER_PRESET ? MAX_SETTINGS_PER_PRESET : srcPreset.setting_array_count);
      dstPreset.settingCount = settingCount;
      for (uint8_t s = 0; s < settingCount; ++s)
      {
        const open_gopro_PresetSetting& srcSetting = srcPreset.setting_array[s];
        PresetSetting& dstSetting = dstPreset.settings[s];
        if (srcSetting.has_id) dstSetting.id = srcSetting.id;
        if (srcSetting.has_value) dstSetting.value = srcSetting.value;
        if (srcSetting.has_is_caption) dstSetting.isCaption = srcSetting.is_caption;
      }
    }
  }
  return true;
}
