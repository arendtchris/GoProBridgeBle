#include <cstdio>
#include <cstdint>

#include "MsgAssembler.h"
#include "PresetIdParser.h"
#include "testmsg4.h"

int main() {
  MsgAssembler assembler;
  uint8_t assembled[MsgAssembler::kMax + 1] = {};
  size_t assembledLen = 0;

  bool complete = false;
  for (size_t i = 0; i < testmsg4.packetCount; ++i) {
    if (assembler.feed(testmsg4.packets[i].data,
                       testmsg4.packets[i].length,
                       assembled,
                       assembledLen)) {
      complete = true;
      break;
    }
  }

  if (!complete) {
    std::printf("FAIL: MsgAssembler did not complete testmsg4\n");
    return 1;
  }

  if (assembledLen != testmsg4.expectedOutputLength) {
    std::printf("FAIL: assembled length=%zu expected=%zu\n",
                assembledLen, testmsg4.expectedOutputLength);
    return 1;
  }

  PresetIdParser parser;
  if (!parser.parse(assembled, assembledLen)) {
    std::printf("FAIL: PresetIdParser rejected F5/F2 message\n");
    return 1;
  }

  // testmsg4 contains 14 presets in total (5 + 3 + 6).
  if (parser.count() != 14) {
    std::printf("FAIL: preset count=%zu expected=14\n", parser.count());
    return 1;
  }

  std::printf("Preset IDs (%zu):\n", parser.count());
  for (size_t i = 0; i < parser.count(); ++i) {
    std::printf("  PRESET[%zu] id=%lu\n",
                i, (unsigned long)parser.getId(i));
  }

  std::printf("PresetIdParser test: PASS\n");
  return 0;
}
