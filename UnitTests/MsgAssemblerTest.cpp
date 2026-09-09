#include <cstdio>
#include <cstdint>
#include <cstddef>

#include "../MsgAssembler.h"
#include "TestMessage.h"
#include "testmsg1.h"
#include "testmsg2.h"
#include "testmsg3.h"
#include "testmsg4.h"
#include "testmsg5.h"

static const TestMessage* const tests[] = {
    &testmsg1,
    &testmsg2,
    &testmsg3,
    &testmsg4,
    &testmsg5,
};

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

            if (test.expectedProtobuf) {
                if (outputLength < 2 || output[0] != 0xF5 || output[1] != 0xF2) {
                    std::printf("FAIL: Expected F5 F2 protobuf response.\n");
                    return false;
                }
                std::printf("OK: GoPro Preset protobuf response detected.\n");
            }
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
    std::printf(" MsgAssembler standalone test suite\n");
    std::printf("========================================\n");

    size_t passed = 0;
    const size_t testCount = sizeof(tests) / sizeof(tests[0]);

    for (size_t i = 0; i < testCount; ++i) {
        if (runTest(*tests[i]))
            ++passed;
    }

    std::printf("\n========================================\n");
    std::printf(" TEST RESULT\n");
    std::printf("========================================\n");
    std::printf("Tests passed: %zu/%zu\n", passed, testCount);

    if (passed != testCount) {
        std::printf("FAIL\n");
        return 1;
    }

    std::printf("PASS\n");
    return 0;
}
