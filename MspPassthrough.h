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

  // Startet beide UARTs und setzt die MSP-Parser für den transparenten Betrieb zurück.
  void begin(HardwareSerial& fcSerial, int8_t fcRx, int8_t fcTx,
             HardwareSerial& auSerial, int8_t auRx, int8_t auTx,
             uint32_t baud = MSP_BAUD);

  // Leitet verfügbare UART-Bytes in beide Richtungen weiter und meldet FC-Frames.
  void update();

  // Registriert den Empfänger für vom FC gelesene MSP-Frames.
  void onFcFrame(FrameCallback cb) { fcFrameCb_ = cb; }

  /** MSP helper bound to Air Unit UART (DisplayPort inject). */
  // Liefert den an die Air-Unit-UART gebundenen MSP-Helfer.
  MSP& airUnitMsp() { return *airMsp_; }
  // Verknüpft den MSP-Helfer für OSD-Ausgaben mit dieser Passthrough-Instanz.
  void setAirUnitMsp(MSP* msp) { airMsp_ = msp; }

  // Meldet, ob die UART-Verbindungen initialisiert wurden.
  bool isReady() const { return ready_; }

  /** Optional: request MSP from FC only (does not go to AU). */
  // Sendet eine leere MSP-v1-Anfrage ausschließlich an den Flight Controller.
  void requestFcV1(uint8_t cmd);

  /** Inject four OSD lines + DRAW to Air Unit via DisplayPort. */
  // Schreibt bis zu vier DisplayPort-Zeilen und löst anschließend das Zeichnen aus.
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
