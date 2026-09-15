#include <Arduino.h>

// Standalone MSP test sketch.
// Reuse only the project's MSP implementation; no GoPro/BLE/WiFi code.
#include "../src/msp.h"
#include "../src/msp.cpp"
#include "MspSequentialQueryTest.h"

// Select exactly one static test case for a test run.
// Change this line to MspTestCase::Kiss when testing a KISS FC.

//constexpr MspTestCase TEST_CASE = MspTestCase::Betaflight;
constexpr MspTestCase TEST_CASE = MspTestCase::Kiss;

HardwareSerial mspSerial(1);
MSP msp;

static void onMspFrame(const MspFrame &frame)
{
  if (!frame.valid) {
    Serial.printf("[MSP] invalid frame: cmd=0x%04X size=%u\n", frame.cmd, frame.size);
    return;
  }

  if (mspSequentialTestIsRunning()) {
    mspSequentialTestHandleFrame(frame);
    return;
  }
  
}

void setup()
{
  Serial.begin(115200);
  delay(500);

  Serial.println();
  Serial.println("================================");
  Serial.println(" EspTest - sequential MSP query");
  Serial.println("================================");
  Serial.printf("MSP UART: RX=%d TX=%d baud=%u\n",
                MSP_RX_PIN, MSP_TX_PIN, MSP_BAUD);
  Serial.printf("Test case: %s\n", TEST_CASE == MspTestCase::Betaflight ? "Betaflight" : "KISS");

  msp.begin(mspSerial, MSP_KISS_RX_PIN, MSP_KISS_TX_PIN, MSP_BAUD);
  msp.setRcChannel(MSP_RC_SHUTTER_CH);
  msp.onFrame(onMspFrame);

  mspSequentialTestStart(msp, TEST_CASE);
}

void loop()
{
  msp.update();
  mspSequentialTestUpdate(msp);
  delay(1);
}
