#include "Esp32CamBridge.h"
#include "AppLog.h"

bool Esp32CamBridge::loadPreset(uint8_t index)
{
  if (!connected_)
  {
    AppLog::println("Load preset: not connected");
    return false;
  }

  const uint32_t presetId = cam_.getPresetId(index);
  if (presetId == 0)
  {
    AppLog::printf("Load preset: invalid index %u\n", index);
    return false;
  }

  uint8_t buf[7];
  const size_t n = cam_.buildLoadPreset(presetId, buf, sizeof(buf));
  if (!n) return false;

  AppLog::printf("Load preset [%u] id=%lu\n",
                 index, static_cast<unsigned long>(presetId));
  return sendCommand(buf, n);
}
