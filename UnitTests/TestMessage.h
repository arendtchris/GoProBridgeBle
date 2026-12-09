#pragma once

#include <cstddef>
#include <cstdint>

struct TestPacket {
    const uint8_t* data;
    size_t length;
};

struct TestMessage {
    const char* name;
    const TestPacket* packets;
    size_t packetCount;
    size_t expectedOutputLength;
    bool expectedProtobuf;
};
