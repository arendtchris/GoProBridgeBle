#include <cstdio>
#include <cstdint>
#include <cstddef>

#include "../src/MsgAssembler.h"
#include "../src/SerialDebug.h"
#include "../src/protobuf/generated/preset_status.pb.h"
#include "testmsg4.h"

extern "C" {
#include <pb_decode.h>
}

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

    (void)outCapacity;
    return true;
}

static bool testDecodePresetStatus()
{
    uint8_t message[MsgAssembler::kMax + 1] = {};
    size_t messageLength = 0;

    if (!assembleTestMessage(message, sizeof(message), messageLength)) {
        return false;
    }

    const uint8_t* protobuf = message + 2;
    const size_t protobufLength = messageLength - 2;

    open_gopro_NotifyPresetStatus status = open_gopro_NotifyPresetStatus_init_zero;
    pb_istream_t stream = pb_istream_from_buffer(protobuf, protobufLength);

    if (!pb_decode(&stream, &open_gopro_NotifyPresetStatus_msg, &status)) {
        std::printf("FAIL: pb_decode(): %s\n", PB_GET_ERROR(&stream));
        return false;
    }

    if (status.preset_group_array_count != 3) {
        std::printf("FAIL: expected 3 preset groups, got %u\n",
                    static_cast<unsigned>(status.preset_group_array_count));
        return false;
    }

    for (unsigned groupIndex = 0;
         groupIndex < status.preset_group_array_count;
         ++groupIndex) {
        const auto& group = status.preset_group_array[groupIndex];

        std::printf("GROUP[%u] id=%d presets=%u settings=",
                    groupIndex,
                    static_cast<int>(group.id),
                    static_cast<unsigned>(group.preset_array_count));

        unsigned totalSettings = 0;
        for (unsigned presetIndex = 0;
             presetIndex < group.preset_array_count;
             ++presetIndex) {
            const auto& preset = group.preset_array[presetIndex];
            totalSettings += static_cast<unsigned>(preset.setting_array_count);

            std::printf("\n  PRESET[%u] id=%d mode=%d title=%d settings=%u",
                        presetIndex,
                        static_cast<int>(preset.id),
                        static_cast<int>(preset.mode),
                        static_cast<int>(preset.title_id),
                        static_cast<unsigned>(preset.setting_array_count));

            for (unsigned settingIndex = 0;
                 settingIndex < preset.setting_array_count;
                 ++settingIndex) {
                const auto& setting = preset.setting_array[settingIndex];
                std::printf("\n    SETTING[%u] id=%d value=%d caption=%s",
                            settingIndex,
                            static_cast<int>(setting.id),
                            static_cast<int>(setting.value),
                            setting.is_caption ? "true" : "false");
            }
        }

        std::printf("\n  TOTAL SETTINGS=%u\n", totalSettings);
    }

    return true;
}

int main()
{
    SerialDebug.setDebug(false);

    const bool passed = testDecodePresetStatus();
    std::printf("\nNanopb preset decode: %s\n", passed ? "PASS" : "FAIL");
    return passed ? 0 : 1;
}
