#include <cstdio>
#include <cstdint>
#include <cstddef>

#include "../MsgAssembler.h"

// -----------------------------------------------------------------------------
// BLE NOTIFY TEST DATA
//
// Paste the raw BLE packets here later. The first packet must include the
// GoPro message header (for example: 0x22 0x2A ... for a 554-byte message).
// Continuation packets start with a byte whose bit 7 is set.
// -----------------------------------------------------------------------------

static const uint8_t packet0[] = {
    0x80, 0x79, 0x10, 0x00, 0x18, 0x01,
    0x40, 0x00, 0x12, 0x27
    // ...
};

static const uint8_t packet1[] = {
    0x81, 0x30, 0x09, 0x3A, 0x06, 0x08,
    0x02, 0x10, 0x01
    // ...
};

static const uint8_t packet2[] = {
    0x82, 0x3A, 0x06, 0x08, 0x79,
    0x10, 0x00, 0x18, 0x01
    // ...
};

// Add more packets as required.

struct TestPacket {
    const uint8_t* data;
    size_t length;
};

static const TestPacket packets[] = {
    { packet0, sizeof(packet0) },
    { packet1, sizeof(packet1) },
    { packet2, sizeof(packet2) },
};

static constexpr size_t packetCount = sizeof(packets) / sizeof(packets[0]);

static void printHex(const uint8_t* data, size_t length)
{
    for (size_t i = 0; i < length; ++i) {
        std::printf("%02X", data[i]);
        if (i + 1 < length)
            std::printf(" ");
    }
    std::printf("\n");
}

int main()
{
    std::printf("========================================\n");
    std::printf(" MsgAssembler standalone test\n");
    std::printf("========================================\n\n");

    MsgAssembler assembler;
    assembler.setDebug(true);

    uint8_t output[MsgAssembler::kMax + 1] = {};
    size_t outputLength = 0;
    size_t completedMessages = 0;

    for (size_t i = 0; i < packetCount; ++i) {
        const uint8_t* data = packets[i].data;
        const size_t length = packets[i].length;

        std::printf("[PACKET %zu] LEN=%zu\n", i, length);
        std::printf("RX: ");
        printHex(data, length);

        const bool complete = assembler.feed(data, length, output, outputLength);

        if (complete) {
            ++completedMessages;

            std::printf("\n========================================\n");
            std::printf(" MESSAGE COMPLETE\n");
            std::printf(" LENGTH: %zu bytes\n", outputLength);
            std::printf("========================================\n");

            std::printf("HEX:\n");
            printHex(output, outputLength);

            if (outputLength >= 2 &&
                output[0] == 0xF5 &&
                output[1] == 0xF2) {
                std::printf("\nOK: GoPro Preset protobuf response detected\n");
                std::printf("    Feature: 0x%02X\n", output[0]);
                std::printf("    Action : 0x%02X\n", output[1]);
            } else {
                std::printf("\nINFO: Message does not start with F5 F2\n");
            }

            std::printf("\n");
        }
    }

    std::printf("========================================\n");
    std::printf(" TEST RESULT\n");
    std::printf("========================================\n");
    std::printf("Packets received : %zu\n", packetCount);
    std::printf("Messages complete: %zu\n", completedMessages);

    if (completedMessages == 0) {
        std::printf("\nFAIL: No complete message assembled.\n");
        return 1;
    }

    std::printf("\nPASS: MsgAssembler produced a complete message.\n");
    return 0;
}
