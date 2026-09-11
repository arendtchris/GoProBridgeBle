#include "ProtoBuff.h"

namespace
{
// Keep this table limited to protobuf messages that have an implemented
// handler. New protobuf handlers can be added here without changing the
// message detection logic.
static constexpr ProtoBuff::Message kMessages[] = {
    {
        0xF5, // Preset Status feature
        0xF2, // NotifyPresetStatus / Get Preset Status response
        ProtoBuff::Action::GetAvailablePresets,
    },
};

static constexpr size_t kMessageCount = sizeof(kMessages) / sizeof(kMessages[0]);
} // namespace

const ProtoBuff::Message* ProtoBuff::findMessage(uint8_t featureId, uint8_t actionId)
{
  for (size_t i = 0; i < kMessageCount; ++i)
  {
    if (kMessages[i].featureId == featureId &&
        kMessages[i].actionId == actionId)
    {
      return &kMessages[i];
    }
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
