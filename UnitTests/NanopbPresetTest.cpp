#include <cstdio>
#include <cstdint>
#include <cstddef>

#include "../src/MsgAssembler.h"
#include "../src/ProtoBuff.h"
#include "../src/SerialDebug.h"
#include "testmsg4.h"

static bool assembleTestMessage(uint8_t* out, size_t outCapacity, size_t& outLength)
{
    MsgAssembler assembler;
    outLength = 0;
    size_t completedMessages = 0;

    for (size_t i = 0; i < testmsg4.packetCount; ++i) {
        if (assembler.feed(testmsg4.packets[i].data,
                           testmsg4.packets[i].length,
                           out,
                           outLength)) {
            ++completedMessages;
        }
    }

    if (completedMessages != 1) {
        std::printf("FAIL: expected one assembled protobuf message, got %zu\n",
                    completedMessages);
        return false;
    }

    if (outLength != testmsg4.expectedOutputLength) {
        std::printf("FAIL: expected %zu assembled bytes, got %zu\n",
                    testmsg4.expectedOutputLength, outLength);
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

static bool testDecodePresetStatus()
{
    uint8_t message[MsgAssembler::kMax + 1] = {};
    size_t messageLength = 0;

    if (!assembleTestMessage(message, sizeof(message), messageLength))
        return false;

    ProtoBuff::PresetStatus status;
    if (!ProtoBuff::decodePresetStatus(message, messageLength, status)) {
        std::printf("FAIL: ProtoBuff::decodePresetStatus()\n");
        return false;
    }

    if (status.groupCount != 3) {
        std::printf("FAIL: expected 3 preset groups, got %u\n",
                    static_cast<unsigned>(status.groupCount));
        return false;
    }

    unsigned totalPresets = 0;
    unsigned totalSettings = 0;

    for (unsigned groupIndex = 0;
         groupIndex < status.groupCount;
         ++groupIndex) {
        const auto& group = status.groups[groupIndex];
        totalPresets += group.presetCount;

        std::printf("GROUP[%u] id=%d presets=%u modes=%u name=\"%s\"\n",
                    groupIndex,
                    static_cast<int>(group.id),
                    static_cast<unsigned>(group.presetCount),
                    static_cast<unsigned>(group.modeCount),
                    group.customName.c_str());

        for (unsigned presetIndex = 0;
             presetIndex < group.presetCount;
             ++presetIndex) {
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

int main()
{
    SerialDebug.setDebug(false);

    const bool passed = testDecodePresetStatus();
    std::printf("\nProtoBuff preset decode: %s\n", passed ? "PASS" : "FAIL");
    return passed ? 0 : 1;
}
