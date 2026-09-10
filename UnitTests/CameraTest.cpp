#include <cstdio>
#include <cstdint>
#include <cstddef>

#include "../Camera.h"
#include "../MsgAssembler.h"
#include "../SerialDebug.h"
#include "TestMessage.h"
#include "testmsg1.h"
#include "testmsg2.h"
#include "testmsg3.h"
#include "testmsg4.h"
#include "testmsg5.h"

using CameraHandler = void (Camera::*)(uint8_t*, size_t);

static bool runMessageTest(const TestMessage& test, Camera& camera, CameraHandler handler)
{
    std::printf("\n========================================\n");
    std::printf("TEST: %s\n", test.name);
    std::printf("Packets: %zu\n", test.packetCount);
    std::printf("Expected output: %zu bytes\n", test.expectedOutputLength);
    std::printf("========================================\n");

    MsgAssembler assembler;
    uint8_t message[MsgAssembler::kMax + 1] = {};
    size_t messageLength = 0;
    size_t completedMessages = 0;

    for (size_t i = 0; i < test.packetCount; ++i) {
        const TestPacket& packet = test.packets[i];

        std::printf("[PACKET %zu] LEN=%zu\n", i, packet.length);
        std::printf("RX: ");
        SerialDebug.printHex(packet.data, packet.length);

        if (assembler.feed(packet.data, packet.length, message, messageLength)) {
            ++completedMessages;

            std::printf("MESSAGE COMPLETE: %zu bytes\n", messageLength);
            std::printf("HEX: ");
            SerialDebug.printHex(message, messageLength);

            // No BLE UUID is involved here. The assembled message is sent
            // directly to the Camera response handler for this test.
            (camera.*handler)(message, messageLength);
        }
    }

    if (completedMessages != 1) {
        std::printf("FAIL: Expected exactly one completed message, got %zu.\n", completedMessages);
        return false;
    }

    if (messageLength != test.expectedOutputLength) {
        std::printf("FAIL: Expected %zu output bytes, got %zu.\n", test.expectedOutputLength, messageLength);
        return false;
    }

    std::printf("PASS\n");
    return true;
}

static bool testCommandResponse(Camera& camera)
{
    const bool passed = runMessageTest(testmsg1, camera, &Camera::onCommandResponse);

    if (!passed) return false;
    if (!camera.cmdResponseReceived()) {
        std::printf("FAIL: Camera::onCommandResponse() did not mark a response received.\n");
        return false;
    }

    std::printf("Command handler called: PASS\n");
    return true;
}

static bool testQueryResponses(Camera& camera)
{
    // These are the recorded regular query responses. The protobuf response
    // test is intentionally kept separate because it has a different payload
    // format and must not be treated as a regular query response.
    const TestMessage* tests[] = {
        &testmsg2,
        &testmsg3,
        &testmsg5,
    };

    for (const TestMessage* test : tests) {
        if (!runMessageTest(*test, camera, &Camera::onQueryResponse)) {
            return false;
        }
    }

    std::printf("Query handlers called: PASS\n");
    return true;
}

static bool testProtobufResponse(Camera& camera)
{
    // testmsg4 is a protobuf response (F5/F2), not a regular query response.
    // Keep it as a dedicated test case so its protobuf parsing can be tested
    // independently from the normal query-response messages.
    camera.clearPresets();

    if (!runMessageTest(testmsg4, camera, &Camera::onQueryResponse)) {
        return false;
    }

    if (!camera.hasPresets()) {
        std::printf("FAIL: Protobuf response did not produce any presets.\n");
        return false;
    }

    std::printf("Protobuf preset response: PASS (%u presets)\n", camera.getPresetCount());
    return true;
}

static bool testSettingResponse(Camera& camera)
{
    // A minimal assembled setting response. The Camera handler only needs
    // the response ID and status for this routing test.
    static const uint8_t settingPacket[] = {
        0x03,       // short start header, message length = 3
        0x22,       // setting response ID
        0x00,       // status: SUCCESS
        0x00,       // third message byte
    };
    static const TestPacket packets[] = {
        { settingPacket, sizeof(settingPacket) },
    };
    static const TestMessage settingMessage = {
        "Setting response 0x22", packets, 1, 3, false
    };

    if (!runMessageTest(settingMessage, camera, &Camera::onSettingResponse)) {
        return false;
    }

    if (!camera.settingResponseReceived()) {
        std::printf("FAIL: Camera::onSettingResponse() did not mark a response received.\n");
        return false;
    }

    if (camera.lastSettingId() != 0x22) {
        std::printf("FAIL: Expected setting ID 0x22, got 0x%02X.\n", camera.lastSettingId());
        return false;
    }

    if (camera.lastSettingStatus() != 0x00) {
        std::printf("FAIL: Expected setting status 0x00, got 0x%02X.\n", camera.lastSettingStatus());
        return false;
    }

    std::printf("Setting handler called: PASS\n");
    return true;
}

int main()
{
    std::printf("========================================\n");
    std::printf(" Camera response handler test\n");
    std::printf("========================================\n");
    SerialDebug.setDebug(true);

    Camera camera;
    camera.setDebug(true);

    const bool commandPassed = testCommandResponse(camera);

    camera.clearCmdResponse();
    const bool queryPassed = testQueryResponses(camera);

    const bool protobufPassed = testProtobufResponse(camera);
    const bool settingPassed = testSettingResponse(camera);

    std::printf("\n========================================\n");
    std::printf(" TEST RESULT\n");
    std::printf("========================================\n");
    std::printf("Command response: %s\n", commandPassed ? "PASS" : "FAIL");
    std::printf("Query responses : %s\n", queryPassed ? "PASS" : "FAIL");
    std::printf("Protobuf response: %s\n", protobufPassed ? "PASS" : "FAIL");
    std::printf("Setting response: %s\n", settingPassed ? "PASS" : "FAIL");

    return (commandPassed && queryPassed && protobufPassed && settingPassed) ? 0 : 1;
}
