#include <cstdio>
#include <cstdint>

#include "../src/ProtoBuff.h"

// Prüft die Registrierung und Aktionszuordnung der bekannten F5/F2-Nachricht.
static bool testKnownMessage()
{
  const uint8_t msg[] = {0xF5, 0xF2, 0x00};

  if (!ProtoBuff::isProtoMessage(msg, sizeof(msg))) {
    std::printf("FAIL: F5/F2 was not recognized as protobuf.\n");
    return false;
  }

  const ProtoBuff::Message* message = ProtoBuff::findMessage(msg[0], msg[1]);
  if (!message) {
    std::printf("FAIL: F5/F2 lookup returned nullptr.\n");
    return false;
  }

  if (message->featureId != 0xF5 || message->actionId != 0xF2) {
    std::printf("FAIL: Wrong message IDs.\n");
    return false;
  }

  if (message->action != ProtoBuff::Action::GetAvailablePresets) {
    std::printf("FAIL: F5/F2 mapped to wrong protobuf handler.\n");
    return false;
  }

  if (ProtoBuff::getAction(0xF5, 0xF2) != ProtoBuff::Action::GetAvailablePresets) {
    std::printf("FAIL: getAction() returned wrong handler.\n");
    return false;
  }

  return true;
}

// Prüft, dass eine nicht unterstützte Aktion weder erkannt noch zugeordnet wird.
static bool testUnknownMessage()
{
  const uint8_t msg[] = {0xF5, 0x99, 0x00};

  if (ProtoBuff::isProtoMessage(msg, sizeof(msg))) {
    std::printf("FAIL: Unknown F5/99 was recognized as protobuf.\n");
    return false;
  }

  if (ProtoBuff::getAction(0xF5, 0x99) != ProtoBuff::Action::None) {
    std::printf("FAIL: Unknown message has a handler.\n");
    return false;
  }

  return true;
}

// Prüft die Erkennung einer bekannten Aktion aus einem Message-Objekt.
static bool testMessageObject()
{
  const ProtoBuff::Message msg = {
      0xF5,
      0xF2,
      ProtoBuff::Action::GetAvailablePresets,
  };

  if (!ProtoBuff::isProtoMessage(msg)) {
    std::printf("FAIL: Known Message object was not recognized.\n");
    return false;
  }

  return true;
}

// Führt Positiv-, Negativ- und Objektprüfungen der Protobuf-Registrierung aus.
int main()
{
  const bool known = testKnownMessage();
  const bool unknown = testUnknownMessage();
  const bool object = testMessageObject();

  std::printf("ProtoBuff known message : %s\n", known ? "PASS" : "FAIL");
  std::printf("ProtoBuff unknown message: %s\n", unknown ? "PASS" : "FAIL");
  std::printf("ProtoBuff Message object : %s\n", object ? "PASS" : "FAIL");

  return (known && unknown && object) ? 0 : 1;
}
