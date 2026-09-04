#include "Esp32CamBridge.h"

bool Esp32CamBridge::registerStatusUpdates() {
  uint8_t buf[16];
  size_t n = cam_.buildRegisterStatusUpdates(buf, sizeof(buf));
  return n && writeChar(GoProBle::QUERY_REQ, buf, n, true);
}
