#include "Esp32CamBridge.h"
#include "AppLog.h"

bool Esp32CamBridge::queryAvailablePresets() {
  if (!connected_) {
    AppLog::println("Get Available Presets: not connected");
    return false;
  }

  uint8_t buf[16];
  const size_t n = cam_.buildQueryAvailablePresets(buf, sizeof(buf));
  if (!n) return false;

  if (debugEnabled_) {
    Serial.print("[Preset] TX: ");
    for (size_t i = 0; i < n; ++i) {
      Serial.printf("%02X%s", buf[i], i + 1 < n ? " " : "");
    }
    Serial.println();
  }

  return writeChar(GoProBle::QUERY_REQ, buf, n, true);
}
