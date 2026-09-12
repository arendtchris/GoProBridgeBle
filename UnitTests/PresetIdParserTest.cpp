#include "PresetIdParser.h"

#include <cassert>
#include <cstdint>
#include <cstdio>

int main()
{
  // F5/F2 + two PresetGroups + three Presets.
  // Preset IDs: 2, 300, 1001.
  const uint8_t message[] = {
      0xF5, 0xF2,
      0x0A, 0x04, 0x12, 0x02, 0x08, 0x02,
      0x0A, 0x0A,
      0x12, 0x03, 0x08, 0xAC, 0x02,
      0x12, 0x03, 0x08, 0xE9, 0x07};

  PresetIdParser parser;
  assert(parser.parse(message, sizeof(message)));
  assert(parser.count() == 3);
  assert(parser.id(0) == 2);
  assert(parser.id(1) == 300);
  assert(parser.id(2) == 1001);

  std::printf("Preset ID parser: PASS (%u IDs)\n", parser.count());
  return 0;
}
