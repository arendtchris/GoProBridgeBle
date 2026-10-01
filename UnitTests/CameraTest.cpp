#include <cstdio>
#include <cstdint>
#include <cstddef>

#include "../src/Camera.h"
#include "../src/MsgAssembler.h"
#include "../src/SerialDebug.h"
#include "../src/GoProProtocol.h"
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
    static const uint8_t settingPacket[] = {
        0x03,
        0x22,
        0x00,
        0x00,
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

static bool testSettingCapabilitiesAreCachedById(Camera& camera)
{
    static uint8_t resolutionResponse[] = {
        GoProProtocol::Command::GET_SETTING_CAPABILITIES,
        GoProProtocol::Value::SUCCESS,
        0x01, 0x01, 0x10,
        0x02, 0x01, 0x20,
    };
    static uint8_t fpsResponse[] = {
        GoProProtocol::Command::GET_SETTING_CAPABILITIES,
        GoProProtocol::Value::SUCCESS,
        0x03, 0x01, 0x30,
        0x04, 0x01, 0x40,
    };

    if (!camera.queueSettingCapabilitiesRequest(GoProProtocol::Setting::RESOLUTION) ||
        !camera.queueSettingCapabilitiesRequest(GoProProtocol::Setting::FPS)) {
        std::printf("FAIL: Could not queue both setting capability requests.\n");
        return false;
    }

    camera.onQueryResponse(resolutionResponse, sizeof(resolutionResponse));
    camera.onQueryResponse(fpsResponse, sizeof(fpsResponse));

    uint8_t count = 0;
    const uint8_t* resolution =
        camera.getSettingCapabilities(GoProProtocol::Setting::RESOLUTION, count);
    if (!resolution || count != 2 || resolution[0] != 0x10 || resolution[1] != 0x20) {
        std::printf("FAIL: Resolution capabilities were not cached independently.\n");
        return false;
    }

    const uint8_t* fps = camera.getSettingCapabilities(GoProProtocol::Setting::FPS, count);
    if (!fps || count != 2 || fps[0] != 0x30 || fps[1] != 0x40) {
        std::printf("FAIL: FPS capabilities were not cached independently.\n");
        return false;
    }

    if (camera.getSettingCapabilitiesRevision(GoProProtocol::Setting::RESOLUTION) != 1 ||
        camera.getSettingCapabilitiesRevision(GoProProtocol::Setting::FPS) != 1) {
        std::printf("FAIL: Capability revisions were not tracked per setting.\n");
        return false;
    }

    std::printf("Setting capability cache by ID: PASS\n");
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
    const bool capabilitiesPassed = testSettingCapabilitiesAreCachedById(camera);

    std::printf("\n========================================\n");
    std::printf(" TEST RESULT\n");
    std::printf("========================================\n");
    std::printf("Command response: %s\n", commandPassed ? "PASS" : "FAIL");
    std::printf("Query responses : %s\n", queryPassed ? "PASS" : "FAIL");
    std::printf("Protobuf response: %s\n", protobufPassed ? "PASS" : "FAIL");
    std::printf("Setting response: %s\n", settingPassed ? "PASS" : "FAIL");
    std::printf("Setting capabilities: %s\n", capabilitiesPassed ? "PASS" : "FAIL");

    return (commandPassed && queryPassed && protobufPassed && settingPassed && capabilitiesPassed) ? 0 : 1;
}
