#include "Esp32CamBridge.h"
#include "AppLog.h"

bool Esp32CamBridge::loadPreset(uint8_t index)
{
  if (!connected_)
  {
    AppLog::println("Load preset: not connected");
    return false;
  }

  if (index >= cam_.getPresetCount())
  {
    AppLog::printf("Load preset: invalid index %u (have %u)\n",
                   index, cam_.getPresetCount());
    return false;
  }

  const uint32_t presetId = cam_.getPresetId(index);

  const size_t n = cam_.buildLoadPreset(presetId, cmdBuf_);
  if (!n)
  {
    return false;
  }

  AppLog::printf("Load preset [%u] id=%lu\n",
                 index, static_cast<unsigned long>(presetId));
  return sendCommand(cmdBuf_, n);
}
