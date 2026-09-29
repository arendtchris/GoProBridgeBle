#pragma once

#include <Arduino.h>
#include <HardwareSerial.h>
#include "msp.h"

/**
 * MspPassthrough – ESP sits between FC and DJI Air Unit.
 *
 *  FC TX → ESP RX  →  ESP TX → AU RX
 *  AU TX → ESP RX  →  ESP TX → FC RX
 *
 * - Transparent byte forward both ways
 * - Parse FC→AU MSP frames (STATUS/RC) for bridge logic
 * - Inject DisplayPort OSD toward the Air Unit (MSP '>' frames)
 */
class MspPassthrough {
public:
  using FrameCallback = void (*)(const MspFrame&);

  void begin(HardwareSerial& fcSerial, int8_t fcRx, int8_t fcTx,
             HardwareSerial& auSerial, int8_t auRx, int8_t auTx,
             uint32_t baud = MSP_BAUD);

  void update();

  void onFcFrame(FrameCallback cb) { fcFrameCb_ = cb; }

  /** MSP helper bound to Air Unit UART (DisplayPort inject). */
  MSP& airUnitMsp() { return *airMsp_; }
  void setAirUnitMsp(MSP* msp) { airMsp_ = msp; }

  bool isReady() const { return ready_; }

  /** Optional: request MSP from FC only (does not go to AU). */
  void requestFcV1(uint8_t cmd);

  /** Inject four OSD lines + DRAW to Air Unit via DisplayPort. */
  void injectDisplayPortOsd(const char* line0, const char* line1,
                            const char* line2, const char* line3,
                            uint8_t col = 0);

private:
  HardwareSerial* fc_ = nullptr;
  HardwareSerial* au_ = nullptr;
  MspParser fcParser_;
  MspParser auParser_;  // optional log/parse AU→FC
  MSP* airMsp_ = nullptr;
  FrameCallback fcFrameCb_ = nullptr;
  bool ready_ = false;
  uint32_t baud_ = 115200;
};
