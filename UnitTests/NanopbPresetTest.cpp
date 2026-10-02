#include <cstdio>
#include <cstdint>
#include <cstddef>

#include "../src/Camera.h"
#include "../src/MsgAssembler.h"
#include "../src/ProtoBuff.h"
#include "../src/SerialDebug.h"
#include "testmsg4.h"

// Setzt testmsg4 zusammen und prüft Länge, Puffergrenze sowie Protobuf-Kennung.
static bool assembleTestMessage(uint8_t* out, size_t outCapacity, size_t& outLength)
{
    MsgAssembler assembler;
    outLength = 0;
    size_t completedMessages = 0;

    for (size_t i = 0; i < testmsg4.packetCount; ++i) {
        if (assembler.feed(testmsg4.packets[i].data, testmsg4.packets[i].length, out, outLength)) {
            ++completedMessages;
        }
    }

    if (completedMessages != 1) {
        std::printf("FAIL: expected one assembled protobuf message, got %zu\n", completedMessages);
        return false;
    }

    if (outLength != testmsg4.expectedOutputLength) {
        std::printf("FAIL: expected %zu assembled bytes, got %zu\n", testmsg4.expectedOutputLength, outLength);
        return false;
    }

    if (outLength < 2 || out[0] != 0xF5 || out[1] != 0xF2) {
        std::printf("FAIL: expected GoPro protobuf header F5/F2\n");
        return false;
    }

    if (outLength > outCapacity) {
        std::printf("FAIL: assembled message exceeds output buffer\n");
        return false;
    }

    return true;
}

// Prüft den älteren Nanopb-Decoder anhand erwarteter Gruppen, Presets und Settings.
static bool testProtoBuffTranslation(const uint8_t* message, size_t messageLength)
{
    ProtoBuff::PresetStatus status;
    if (!ProtoBuff::decodePresetStatus(message, messageLength, status)) {
        std::printf("FAIL: ProtoBuff::decodePresetStatus()\n");
        return false;
    }

    if (status.groupCount != 3) {
        std::printf("FAIL: expected 3 preset groups, got %u\n",  static_cast<unsigned>(status.groupCount));
        return false;
    }

    unsigned totalPresets = 0;
    unsigned totalSettings = 0;

    for (unsigned groupIndex = 0; groupIndex < status.groupCount; ++groupIndex) {
        const auto& group = status.groups[groupIndex];
        totalPresets += group.presetCount;

        std::printf("GROUP[%u] id=%d presets=%u modes=%u name=\"%s\"\n",
                    groupIndex,
                    static_cast<int>(group.id),
                    static_cast<unsigned>(group.presetCount),
                    static_cast<unsigned>(group.modeCount),
                    group.customName.c_str());

        for (unsigned presetIndex = 0; presetIndex < group.presetCount; ++presetIndex) {
            const auto& preset = group.presets[presetIndex];
            totalSettings += preset.settingCount;

            std::printf("  PRESET[%u] id=%d mode=%d title=%d settings=%u name=\"%s\"\n",
                        presetIndex,
                        static_cast<int>(preset.id),
                        static_cast<int>(preset.mode),
                        static_cast<int>(preset.titleId),
                        static_cast<unsigned>(preset.settingCount),
                        preset.customName.c_str());

            for (unsigned settingIndex = 0;
                 settingIndex < preset.settingCount;
                 ++settingIndex) {
                const auto& setting = preset.settings[settingIndex];
                std::printf("    SETTING[%u] id=%d value=%d caption=%s\n",
                            settingIndex,
                            static_cast<int>(setting.id),
                            static_cast<int>(setting.value),
                            setting.isCaption ? "true" : "false");
            }
        }
    }

    if (totalPresets != 14) {
        std::printf("FAIL: expected 14 presets, got %u\n", totalPresets);
        return false;
    }

    if (totalSettings != 38) {
        std::printf("FAIL: expected 38 settings, got %u\n", totalSettings);
        return false;
    }

    return true;
}

// Prüft, ob Camera die dekodierten Preset-, Gruppen- und Setting-Daten übernimmt.
static bool testCameraIntegration(const uint8_t* message, size_t messageLength)
{
    Camera camera;
    camera.setDebug(false);
    camera.onQueryResponse(const_cast<uint8_t*>(message), messageLength);

    if (camera.getPresetGroupCount() != 3) {
        std::printf("FAIL: Camera expected 3 preset groups, got %u\n",
                    static_cast<unsigned>(camera.getPresetGroupCount()));
        return false;
    }

    if (camera.getPresetCount() != 14) {
        std::printf("FAIL: Camera expected 14 presets, got %u\n",
                    static_cast<unsigned>(camera.getPresetCount()));
        return false;
    }

    const Camera::PresetInfo* firstPreset = camera.getPreset(0);
    if (!firstPreset) {
        std::printf("FAIL: Camera first preset missing\n");
        return false;
    }

    if (firstPreset->id != 0 || firstPreset->groupId != 1000 ||
        firstPreset->mode != 12 || firstPreset->titleId != 1) {
        std::printf("FAIL: Camera first preset translation mismatch\n");
        return false;
    }

    if (firstPreset->settingCount != 3) {
        std::printf("FAIL: Camera first preset expected 3 settings, got %u\n",
                    static_cast<unsigned>(firstPreset->settingCount));
        return false;
    }

    if (firstPreset->settings[0].id != 2 ||
        firstPreset->settings[0].value != 1 ||
        !firstPreset->settings[0].isCaption) {
        std::printf("FAIL: Camera first setting translation mismatch\n");
        return false;
    }

    const Camera::PresetGroupInfo* firstGroup = camera.getPresetGroup(0);
    if (!firstGroup || firstGroup->id != 1000 || firstGroup->presetCount != 5) {
        std::printf("FAIL: Camera first group translation mismatch\n");
        return false;
    }

    return true;
}

// Führt Paketaufbau, Decoderprüfung und Kamera-Integrationstest aus.
int main()
{
    SerialDebug.setDebug(false);

    uint8_t message[MsgAssembler::kMax + 1] = {};
    size_t messageLength = 0;

    const bool assembled = assembleTestMessage(message, sizeof(message), messageLength);
    const bool protoPassed = assembled && testProtoBuffTranslation(message, messageLength);
    const bool cameraPassed = assembled && testCameraIntegration(message, messageLength);

    std::printf("\nProtoBuff preset decode: %s\n", protoPassed ? "PASS" : "FAIL");
    std::printf("Camera protobuf integration: %s\n", cameraPassed ? "PASS" : "FAIL");
    return (assembled && protoPassed && cameraPassed) ? 0 : 1;
}
