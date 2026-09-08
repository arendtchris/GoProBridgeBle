#include "PresetStatus.h"

#include <Arduino.h>
#include "Esp32CamBridge.h"

// Defined by GoProBridgeBle.ino.
extern Esp32CamBridge bridge;

namespace {
TaskHandle_t taskHandle = nullptr;

void presetStatusTask(void*) {
  bool queriedForConnection = false;

  for (;;) {
    const bool connected = bridge.isConnected();

    if (!connected) {
      queriedForConnection = false;
    } else if (!queriedForConnection) {
      // connectAuto()/finishConnect() waits for Hardware Info before it
      // returns, so the first connected state here is intentionally queried
      // after Hardware Info has completed.
      delay(100);
      if (bridge.isConnected()) {
        if (bridge.queryAvailablePresets()) {
          Serial.println("[Preset] Get Available Presets requested");
        } else {
          Serial.println("[Preset] Get Available Presets failed");
        }
        queriedForConnection = true;
      }
    }

    vTaskDelay(pdMS_TO_TICKS(100));
  }
}
} // namespace

void presetStatusStart() {
  if (taskHandle) return;
  xTaskCreate(presetStatusTask, "PresetStatus", 4096, nullptr, 1, &taskHandle);
}

// Start after global construction. The task waits until the bridge is actually
// connected, so it does not send anything before NimBLE/GATT is ready.
namespace {
struct PresetStatusAutoStart {
  PresetStatusAutoStart() { presetStatusStart(); }
} presetStatusAutoStart;
}
