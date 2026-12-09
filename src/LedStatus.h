#pragma once

#include <Arduino.h>
#include <NimBLEDevice.h>
#include "config.h"

/**
 * LED feedback for GoPro BLE connection state.
 *
 * The status machine runs in its own FreeRTOS task because BLE scan/connect
 * operations in Esp32CamBridge can block the Arduino loop for several seconds.
 */
class LedStatus {
public:
  // Startet den Status-Task, der bis zur Initialisierung von NimBLE wartet.
  LedStatus() {
    // Global objects are constructed before setup(); start the task here and
    // let it wait until the NimBLE stack has been initialized.
    xTaskCreate(ledTaskEntry, "GoProLed", 2048, this, 1, &task_);
  }

  // Beendet den Status-Task, falls er noch läuft.
  ~LedStatus() {
    if (task_) {
      vTaskDelete(task_);
      task_ = nullptr;
    }
  }

  // Kept as an explicit API for setup code. The worker is already running.
  // Behält einen Setup-Einstiegspunkt bei; die Initialisierung läuft im Konstruktor.
  void begin() {}

private:
  // Task-Einstiegspunkt, der die LED-Schleife auf dem Objekt startet.
  static void ledTaskEntry(void* arg) {
    static_cast<LedStatus*>(arg)->taskLoop();
    vTaskDelete(nullptr);
  }

  // Aktualisiert die LED dauerhaft passend zu Verbindungs- und Blinkzustand.
  void taskLoop() {
    bool previousConnected = false;
    bool initialized = false;
    bool pulseActive = false;
    uint32_t pulseUntil = 0;
    uint32_t lastToggle = millis();
    bool ledOn = false;

    for (;;) {
      if (!NimBLEDevice::isInitialized()) {
        digitalWrite(GO_PRO_LED_PIN, LOW);
        vTaskDelay(pdMS_TO_TICKS(100));
        continue;
      }

      if (!initialized) {
        pinMode(GO_PRO_LED_PIN, OUTPUT);
        digitalWrite(GO_PRO_LED_PIN, LOW);
        initialized = true;
        previousConnected = false;
        lastToggle = millis();
      }

      const bool connected = !NimBLEDevice::getConnectedClients().empty();
      const uint32_t now = millis();

      // BLE connection edge: fast blink for one second.
      if (connected && !previousConnected) {
        pulseActive = true;
        pulseUntil = now + 1000;
        lastToggle = now;
        ledOn = false;
        digitalWrite(GO_PRO_LED_PIN, LOW);
      }

      if (!connected) {
        // Waiting / reconnecting: slow blink.
        pulseActive = false;
        if (now - lastToggle >= 500) {
          lastToggle = now;
          ledOn = !ledOn;
          digitalWrite(GO_PRO_LED_PIN, ledOn ? HIGH : LOW);
        }
      } else if (pulseActive) {
        // Connected: fast blink, then permanently on.
        if (now - lastToggle >= 125) {
          lastToggle = now;
          ledOn = !ledOn;
          digitalWrite(GO_PRO_LED_PIN, ledOn ? HIGH : LOW);
        }
        if ((int32_t)(now - pulseUntil) >= 0) {
          pulseActive = false;
          ledOn = true;
          digitalWrite(GO_PRO_LED_PIN, HIGH);
        }
      } else {
        digitalWrite(GO_PRO_LED_PIN, HIGH);
      }

      previousConnected = connected;
      vTaskDelay(pdMS_TO_TICKS(20));
    }
  }

  TaskHandle_t task_ = nullptr;
};
