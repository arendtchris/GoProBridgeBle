#include <cstdio>
#include <cstdint>
#include <cstddef>

#include "../MsgAssembler.h"
#include "TestMessage.h"
#include "testmsg1.h"

static void printHex(const uint8_t* data, size_t length)
{
    for (size_t i = 0; i < length; ++i) {
        std::printf("%02X", data[i]);
        if (i + 1 < length)
            std::printf(" ");
    }
    std::printf("\n");
}

static bool runTest(const TestMessage& test)
{
    std::printf("\n========================================\n");
    std::printf("TEST: %s\n", test.name);
    std::printf("Packets: %zu\n", test.packetCount);
    std::printf("Expected output: %zu bytes\n", test.expectedOutputLength);
    std::printf("========================================\n");

    MsgAssembler assembler;
    assembler.setDebug(true);

    uint8_t output[MsgAssembler::kMax + 1] = {};
    size_t outputLength = 0;
    size_t completedMessages = 0;

    for (size_t i = 0; i < test.packetCount; ++i) {
        const TestPacket& packet = test.packets[i];

        std::printf("[PACKET %zu] LEN=%zu\n", i, packet.length);
        std::printf("RX: ");
        printHex(packet.data, packet.length);

        const bool complete = assembler.feed(
            packet.data, packet.length, output, outputLength);

        if (complete) {
            ++completedMessages;

            std::printf("MESSAGE COMPLETE: %zu bytes\n", outputLength);
            std::printf("HEX: ");
            printHex(output, outputLength);
        }
    }

    if (completedMessages != 1) {
        std::printf("FAIL: Expected exactly one completed message, got %zu.\n",
                    completedMessages);
        return false;
    }

    if (outputLength != test.expectedOutputLength) {
        std::printf("FAIL: Expected %zu output bytes, got %zu.\n",
                    test.expectedOutputLength, outputLength);
        return false;
    }

    std::printf("PASS\n");
    return true;
}

int main()
{
    std::printf("========================================\n");
    std::printf(" MsgAssembler test: testmsg1\n");
    std::printf("========================================\n");

    const bool passed = runTest(testmsg1);

    std::printf("\n========================================\n");
    std::printf(" TEST RESULT\n");
    std::printf("========================================\n");
    std::printf("testmsg1: %s\n", passed ? "PASS" : "FAIL");

    return passed ? 0 : 1;
}
