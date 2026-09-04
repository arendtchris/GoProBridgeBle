#include "Esp32CamBridge.h"

bool Esp32CamBridge::registerSettingUpdates() {
  uint8_t buf[8];
  size_t n = cam_.buildRegisterSettingUpdates(buf, sizeof(buf));
  return n && writeChar(GoProBle::QUERY_REQ, buf, n, true);
}
