#include <cstddef>
#include <cstdint>
#include <cstdio>

#include "../src/MsgAssembler.h"
#include "../src/PresetIdParser.h"
#include "../src/ProtoBuff.h"
#include "testmsg4.h"

// Setzt die Beispielpakete zu einer vollständigen testmsg4-Nachricht zusammen.
static bool assembleTestmsg4(uint8_t* out, size_t outCapacity, size_t& outLength)
{
  MsgAssembler assembler;
  outLength = 0;
  bool complete = false;

  for (size_t i = 0; i < testmsg4.packetCount; ++i)
  {
    if (assembler.feed(testmsg4.packets[i].data,
                       testmsg4.packets[i].length,
                       out,
                       outLength))
    {
      complete = true;
      break;
    }
  }

  if (!complete)
  {
    std::printf("FAIL: MsgAssembler did not complete testmsg4\n");
    return false;
  }

  if (outLength != testmsg4.expectedOutputLength)
  {
    std::printf("FAIL: assembled length=%zu expected=%zu\n",
                outLength, testmsg4.expectedOutputLength);
    return false;
  }

  if (outLength < 2 || out[0] != 0xF5 || out[1] != 0xF2)
  {
    std::printf("FAIL: expected F5/F2 header\n");
    return false;
  }

  if (outLength > outCapacity)
  {
    std::printf("FAIL: assembled message exceeds buffer\n");
    return false;
  }

  return true;
}

/** Slim decoder: groups + id/mode/titleId (settings not stored). */
// Prüft Preset-Gruppen, Preset-Metadaten und deren flache Darstellung.
static bool testProtoBuffDecode(const uint8_t* message, size_t messageLength)
{
  ProtoBuff::PresetStatus status;
  if (!ProtoBuff::decodePresetStatus(message, messageLength, status))
  {
    std::printf("FAIL: ProtoBuff::decodePresetStatus()\n");
    return false;
  }

  if (status.groupCount != 3)
  {
    std::printf("FAIL: expected 3 groups, got %u\n",
                static_cast<unsigned>(status.groupCount));
    return false;
  }

  unsigned totalPresets = 0;
  for (unsigned gi = 0; gi < status.groupCount; ++gi)
  {
    const auto& group = status.groups[gi];
    totalPresets += group.presetCount;

    std::printf("GROUP[%u] id=%d presets=%u\n",
                gi,
                static_cast<int>(group.id),
                static_cast<unsigned>(group.presetCount));

    for (unsigned pi = 0; pi < group.presetCount; ++pi)
    {
      const auto& preset = group.presets[pi];
      char fallback[16];
      const char* label = ProtoBuff::titleLabel(preset.titleId, preset.customName,
                                                fallback, sizeof(fallback));
      std::printf("  PRESET[%u] id=%d mode=%d titleId=%d label=%s\n",
                  pi,
                  static_cast<int>(preset.id),
                  static_cast<int>(preset.mode),
                  static_cast<int>(preset.titleId),
                  label);
    }
  }

  if (totalPresets != 14)
  {
    std::printf("FAIL: expected 14 presets, got %u\n", totalPresets);
    return false;
  }

  const auto& g0 = status.groups[0];
  if (g0.id != 1000 || g0.presetCount != 5)
  {
    std::printf("FAIL: group[0] id=%d presets=%u (expected 1000/5)\n",
                static_cast<int>(g0.id),
                static_cast<unsigned>(g0.presetCount));
    return false;
  }

  const auto& p0 = g0.presets[0];
  if (p0.id != 0 || p0.mode != 12 || p0.titleId != 1)
  {
    std::printf("FAIL: preset[0] id=%d mode=%d title=%d (expected 0/12/1)\n",
                static_cast<int>(p0.id),
                static_cast<int>(p0.mode),
                static_cast<int>(p0.titleId));
    return false;
  }

  // titleId 1 → STANDARD
  char fb[16];
  const char* lab = ProtoBuff::titleLabel(p0.titleId, p0.customName, fb, sizeof(fb));
  if (strcmp(lab, "STANDARD") != 0)
  {
    std::printf("FAIL: titleLabel(1) expected STANDARD got %s\n", lab);
    return false;
  }

  if (status.groups[1].id != 1001 || status.groups[2].id != 1002)
  {
    std::printf("FAIL: group ids expected 1000/1001/1002\n");
    return false;
  }

  // Flatten path (what Camera should use)
  ProtoBuff::FlatPreset flat[ProtoBuff::MAX_FLAT_PRESETS];
  const uint8_t flatCount = status.flatten(flat, ProtoBuff::MAX_FLAT_PRESETS);
  if (flatCount != 14)
  {
    std::printf("FAIL: flatten count=%u expected=14\n",
                static_cast<unsigned>(flatCount));
    return false;
  }
  if (flat[0].id != 0 || flat[0].groupId != 1000 || flat[0].titleId != 1)
  {
    std::printf("FAIL: flat[0] mismatch\n");
    return false;
  }

  std::printf("ProtoBuff slim decode: PASS\n");
  return true;
}

// Prüft den schlanken ID-Parser anhand der erwarteten Preset-Anzahl und IDs.
static bool testPresetIdParserSmoke(const uint8_t* message, size_t messageLength)
{
  PresetIdParser parser;
  if (!parser.parse(message, messageLength))
  {
    std::printf("FAIL: PresetIdParser rejected F5/F2 message\n");
    return false;
  }

  if (parser.count() != 14)
  {
    std::printf("FAIL: PresetIdParser count=%u expected=14\n",
                static_cast<unsigned>(parser.count()));
    return false;
  }

  if (parser.id(0) != 0)
  {
    std::printf("FAIL: PresetIdParser first id=%lu expected=0\n",
                static_cast<unsigned long>(parser.id(0)));
    return false;
  }

  std::printf("PresetIdParser smoke (14 IDs): PASS\n");
  return true;
}

// Führt Paketaufbau und beide Decoder-Prüfungen aus und liefert den Testerfolg.
int main()
{
  uint8_t assembled[MsgAssembler::kMax + 1] = {};
  size_t assembledLength = 0;

  if (!assembleTestmsg4(assembled, sizeof(assembled), assembledLength))
    return 1;

  const bool fullOk = testProtoBuffDecode(assembled, assembledLength);
  const bool idsOk = testPresetIdParserSmoke(assembled, assembledLength);

  std::printf("\nPreset parser tests: %s\n",
              (fullOk && idsOk) ? "PASS" : "FAIL");
  return (fullOk && idsOk) ? 0 : 1;
}
