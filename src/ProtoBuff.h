#pragma once

#include <stddef.h>
#include <stdint.h>

class ProtoBuff
{
public:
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

  // Look up a protobuf message by its Feature ID / Action ID pair.
  static const Message* findMessage(uint8_t featureId, uint8_t actionId);

  // Check whether an already decoded message is a known protobuf message.
  static bool isProtoMessage(const Message& msg);

  // Check whether the first two bytes of a payload identify a known
  // protobuf message. A protobuf payload always starts with Feature ID,
  // Action ID, followed by the serialized protobuf data.
  static bool isProtoMessage(const uint8_t* data, size_t length);

  // Return the handler/action for a known message, or Action::None.
  static Action getAction(uint8_t featureId, uint8_t actionId);
};
