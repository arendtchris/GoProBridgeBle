#include <Arduino.h>

// Standalone MSP test sketch.
// Reuse only the project's MSP implementation; no GoPro/BLE/WiFi code.
#include "../src/msp.h"
#include "../src/msp.cpp"

HardwareSerial mspSerial(1);
MSP msp;

static uint32_t lastStatusRequest = 0;
static uint32_t lastRcRequest = 0;

static void onMspFrame(const MspFrame &frame)
{
  if (!frame.valid)
  {
    Serial.printf("[MSP] invalid frame: cmd=0x%04X size=%u\n",
                  frame.cmd, frame.size);
    return;
  }

  if (frame.cmd == MSP::CMD_STATUS)
  {
    Serial.printf("[MSP] STATUS: %s\n",
                  msp.isArmed(frame) ? "ARMED" : "DISARMED");
    return;
  }

  if (frame.cmd == MSP::CMD_RC)
  {
    uint16_t value = 0;
    if (msp.rcChannel(frame, value))
    {
      Serial.printf("[MSP] RC: CH%u=%u\n",
                    (unsigned)(msp.getRcChannel() + 1),
                    (unsigned)value);
    }
    return;
  }

  Serial.printf("[MSP] RX: %s cmd=0x%04X size=%u\n",
                frame.isV2 ? "v2" : "v1",
                frame.cmd,
                frame.size);
}

void setup()
{
  Serial.begin(115200);
  delay(500);

  Serial.println();
  Serial.println("================================");
  Serial.println(" EspTest - MSP only");
  Serial.println("================================");
  Serial.printf("MSP UART: RX=%d TX=%d baud=%u\n",
                MSP_RX_PIN, MSP_TX_PIN, MSP_BAUD);

  msp.begin(mspSerial, MSP_RX_PIN, MSP_TX_PIN, MSP_BAUD);
  msp.setRcChannel(MSP_RC_SHUTTER_CH);
  msp.onFrame(onMspFrame);

  Serial.println("MSP test started.");
  Serial.println("Polling MSP_STATUS and MSP_RC...");
}

void loop()
{
  msp.update();

  const uint32_t now = millis();

  if (now - lastStatusRequest >= MSP_STATUS_POLL_MS)
  {
    lastStatusRequest = now;
    msp.sendV1(MSP::CMD_STATUS);
  }

  if (now - lastRcRequest >= MSP_RC_POLL_MS)
  {
    lastRcRequest = now;
    msp.sendV1(MSP::CMD_RC);
  }

  delay(1);
}
