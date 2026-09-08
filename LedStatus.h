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
  }

  void update() {
    const uint32_t now = millis();
    uint32_t interval = 0;

    switch (state_) {
      case State::Connecting:
        interval = 500;   // slow: 1 Hz blink
        break;
      case State::ConnectedPulse:
        interval = 125;   // fast: 4 Hz blink
        break;
      case State::Connected:
        set(true);
        return;
      case State::Disconnected:
      default:
        set(false);
        return;
    }

    if (now - lastToggle_ >= interval) {
      lastToggle_ = now;
      set(!ledOn_);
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

  void service() {
    if (state_ == State::ConnectedPulse && (int32_t)(millis() - pulseUntil_) >= 0) {
      state_ = State::Connected;
      set(true);
      return;
    }
    update();
  }

private:
  enum class State : uint8_t {
    Disconnected,
    Connecting,
    ConnectedPulse,
    Connected
  };

  void set(bool on) {
    ledOn_ = on;
    digitalWrite(GO_PRO_LED_PIN, on ? HIGH : LOW);
  }

  State state_ = State::Disconnected;
  bool ledOn_ = false;
  uint32_t lastToggle_ = 0;
  uint32_t pulseUntil_ = 0;
};
