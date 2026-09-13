#include "ProtoBuff.h"
#include "PresetIdParser.h"

namespace
{
static constexpr ProtoBuff::Message kMessages[] = {
    {
        0xF5,
        0xF2,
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

bool ProtoBuff::decodePresetStatus(const uint8_t* data, size_t length, PresetStatus& out)
{
  // Lightweight preset handling: only decode the preset IDs we need.
  // Do not use nanopb in the NimBLE host task.
  PresetIdParser parser;
  if (!parser.parse(data, length))
    return false;

  out.clear();
  out.groupCount = 1;

  PresetGroup& group = out.groups[0];
  group.id = 0;
  group.icon = 0;
  group.canAddPreset = false;
  group.activePresetId = 0;
  group.presetCount = parser.count() > MAX_PRESETS_PER_GROUP
                          ? MAX_PRESETS_PER_GROUP
                          : parser.count();

  for (uint8_t i = 0; i < group.presetCount; ++i)
  {
    group.presets[i].id = static_cast<int32_t>(parser.id(i));
    group.presets[i].groupId = group.id;
    group.presets[i].visible = true;
  }

  return parser.count() > 0;
}
