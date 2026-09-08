#pragma once

#include <Arduino.h>
#include "config.h"

/** LED feedback for GoPro BLE connection state. */
class LedStatus {
public:
  void begin() {
    pinMode(GO_PRO_LED_PIN, OUTPUT);
    set(false);
    state_ = State::Disconnected;
    lastToggle_ = millis();

    // The BLE connect/scan code contains blocking waits. Run the LED state
    // machine independently so the feedback remains visible during those waits.
    if (!task_) {
      xTaskCreate(ledTaskEntry, "GoProLed", 2048, this, 1, &task_);
    }
  }

  void connecting() {
    state_ = State::Connecting;
    lastToggle_ = millis();
    set(true); // immediate feedback, then slow blink
  }

  void connected() {
    state_ = State::ConnectedPulse;
    pulseUntil_ = millis() + 1000;
    lastToggle_ = millis();
    set(false);
  }

  void disconnected() {
    state_ = State::Disconnected;
    set(false);
  }

private:
  enum class State : uint8_t {
    Disconnected,
    Connecting,
    ConnectedPulse,
    Connected
  };

  static void ledTaskEntry(void* arg) {
    static_cast<LedStatus*>(arg)->taskLoop();
    vTaskDelete(nullptr);
  }

  void taskLoop() {
    for (;;) {
      const uint32_t now = millis();

      switch (state_) {
        case State::Connecting:
          if (now - lastToggle_ >= 500) {       // slow: 1 Hz
            lastToggle_ = now;
            set(!ledOn_);
          }
          break;

        case State::ConnectedPulse:
          if (now - lastToggle_ >= 125) {       // fast: 4 Hz
            lastToggle_ = now;
            set(!ledOn_);
          }
          if ((int32_t)(now - pulseUntil_) >= 0) {
            state_ = State::Connected;
            set(true);
          }
          break;

        case State::Connected:
          set(true);
          break;

        case State::Disconnected:
        default:
          set(false);
          break;
      }

      vTaskDelay(pdMS_TO_TICKS(20));
    }
  }

  void set(bool on) {
    ledOn_ = on;
    digitalWrite(GO_PRO_LED_PIN, on ? HIGH : LOW);
  }

  volatile State state_ = State::Disconnected;
  volatile bool ledOn_ = false;
  volatile uint32_t lastToggle_ = 0;
  volatile uint32_t pulseUntil_ = 0;
  TaskHandle_t task_ = nullptr;
};
