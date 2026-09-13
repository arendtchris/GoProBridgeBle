#include <cstddef>
#include <cstdint>
#include <cstdio>

#include "../src/MsgAssembler.h"
#include "../src/PresetIdParser.h"
#include "testmsg4.h"

int main()
{
  MsgAssembler assembler;
  uint8_t assembled[MsgAssembler::kMax + 1] = {};
  size_t assembledLength = 0;
  bool complete = false;

  for (size_t i = 0; i < testmsg4.packetCount; ++i)
  {
    if (assembler.feed(testmsg4.packets[i].data,
                       testmsg4.packets[i].length,
                       assembled,
                       assembledLength))
    {
      complete = true;
      break;
    }
  }

  if (!complete)
  {
    std::printf("FAIL: MsgAssembler did not complete testmsg4\n");
    return 1;
  }

  if (assembledLength != testmsg4.expectedOutputLength)
  {
    std::printf("FAIL: assembled length=%zu expected=%zu\n",
                assembledLength, testmsg4.expectedOutputLength);
    return 1;
  }

  PresetIdParser parser;
  if (!parser.parse(assembled, assembledLength))
  {
    std::printf("FAIL: PresetIdParser rejected F5/F2 message\n");
    return 1;
  }

  if (parser.count() != 14)
  {
    std::printf("FAIL: preset count=%u expected=14\n",
                static_cast<unsigned>(parser.count()));
    return 1;
  }

  std::printf("Preset IDs (%u):\n", static_cast<unsigned>(parser.count()));
  for (uint8_t i = 0; i < parser.count(); ++i)
    std::printf("  PRESET[%u] id=%lu\n",
                static_cast<unsigned>(i),
                static_cast<unsigned long>(parser.id(i)));

  std::printf("PresetIdParser test: PASS\n");
  return 0;
}
