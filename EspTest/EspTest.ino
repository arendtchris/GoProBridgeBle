#include <Arduino.h>
// TEst-wide pin and baud-rate configuration.
#include "config.h"
// Standalone MSP test sketch.
// Reuse only the project's MSP implementation; no GoPro/BLE/WiFi code.
#include "../src/msp.h"
#include "../src/msp.cpp"

// Include AppSettings implementation for the standalone test build.
#include "../src/AppSettings.cpp"

#include "MspSequentialQueryTest.h"

// Select exactly one static test case for a test run.
// Change this line to MspTestCase::Kiss when testing a KISS FC.

//constexpr MspTestCase TEST_CASE = MspTestCase::Betaflight;
constexpr MspTestCase TEST_CASE = MspTestCase::Kiss;

HardwareSerial mspSerial(1);


// Settings storage used by the MSP class.
AppSettings appSettings;

// MSP helper used to generate and send MSP/DisplayPort frames to the Air Unit.
MSP msp(appSettings);


// Leitet gültige Frames an den laufenden Sequenztest weiter.
static void onMspFrame(const MspFrame &frame) {
  if (!frame.valid) {
    Serial.printf("[MSP] invalid frame: cmd=0x%04X size=%u\n", frame.cmd, frame.size);
    return;
  }

  if (mspSequentialTestIsRunning()) {
    mspSequentialTestHandleFrame(frame);
    return;
  }
}

// Initialisiert UART und MSP und startet den ausgewählten Sequenztest.
void setup() {
  Serial.begin(115200);
  delay(500);

  Serial.println();
  Serial.println("================================");
  Serial.println(" EspTest - sequential MSP query");
  Serial.println("================================");
  Serial.printf("MSP UART: RX=%d TX=%d baud=%u\n",
                MSP_RX_PIN, MSP_TX_PIN, MSP_BAUD);
  Serial.printf("Test case: %s\n", TEST_CASE == MspTestCase::Betaflight ? "Betaflight" : "KISS");

  msp.begin(mspSerial, KISS_RX_PIN, KISS_TX_PIN, MSP_BAUD);

  msp.onFrame(onMspFrame);

  mspSequentialTestStart(msp, TEST_CASE);
}

// Bedient MSP-Empfang und den zeitgesteuerten Ablauf des Sequenztests.
void loop() {
  msp.update();
  mspSequentialTestUpdate(msp);
  delay(1);
}
