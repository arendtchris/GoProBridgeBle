#include <cstdio>
#include <cstddef>
#include <cstdint>

#include "../MsgAssembler.h"

// Replace these placeholders with the captured BLE notification packets.
static const uint8_t packet0[] = { 0x00 };
static const uint8_t packet1[] = { 0x00 };
static const uint8_t packet2[] = { 0x00 };

struct TestPacket { const uint8_t* data; size_t length; };
static const TestPacket packets[] = {
  { packet0, sizeof(packet0) },
  { packet1, sizeof(packet1) },
  { packet2, sizeof(packet2) },
};

static void printHex(const uint8_t* data, size_t length) {
  for (size_t i = 0; i < length; ++i) {
    std::printf("%02X%s", static_cast<unsigned>(data[i]), i + 1 < length ? " " : "");
  }
  std::printf("\n");
}

int main() {
  MsgAssembler assembler;
  uint8_t output[MsgAssembler::kMax + 1] = {};
  size_t outputLength = 0;
  size_t completed = 0;

  const size_t packetCount = sizeof(packets) / sizeof(packets[0]);
  for (size_t i = 0; i < packetCount; ++i) {
    std::printf("[PACKET %zu] LEN=%zu\nRX: ", i, packets[i].length);
    printHex(packets[i].data, packets[i].length);

    if (assembler.feed(packets[i].data, packets[i].length, output, outputLength)) {
      ++completed;
      std::printf("MESSAGE COMPLETE: %zu bytes\n", outputLength);
      printHex(output, outputLength);
      if (outputLength >= 2 && output[0] == 0xF5 && output[1] == 0xF2)
        std::printf("OK: F5 F2 preset protobuf response\n");
      else
        std::printf("INFO: message does not start with F5 F2\n");
    }
  }

  std::printf("Packets: %zu  Complete messages: %zu\n", packetCount, completed);
  std::printf("PASS: test executable completed.\n");
  return 0;
}
