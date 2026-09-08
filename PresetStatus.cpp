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
      // Wait until Hardware Info has been received. connectAuto()/finishConnect()
      // requests it synchronously, but connected_ becomes true earlier in the
      // BLE lifecycle.
      if (bridge.isEncrypted() && !bridge.camera().getModelName().empty()) {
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

// Start after global construction. The worker waits until the bridge is ready.
namespace {
struct PresetStatusAutoStart {
  PresetStatusAutoStart() { presetStatusStart(); }
} presetStatusAutoStart;
}
