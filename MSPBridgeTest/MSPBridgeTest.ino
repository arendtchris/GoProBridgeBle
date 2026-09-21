#include <Arduino.h>
#include "config.h"
#include "../src/msp.h"
#include "../src/msp.cpp"

HardwareSerial kissSerial(1);
HardwareSerial airUnitSerial(0);

MspParser fcParser;
MspParser airUnitParser;

static void logParsedFrame(const char *label, MspParser &parser, uint8_t b)
{
  MspFrame frame;
  if (parser.feed(b, frame)) {
    Serial.printf("%s frame: dir=%c version=%u cmd=0x%02X size=%u\n",
                  label, frame.direction, frame.isV2 ? 2 : 1, frame.cmd, frame.size);
  }
}

// Test-only DisplayPort sender.
// Do not change src/msp.cpp: the test needs MSP '>' direction for
// ESP32 -> Air Unit DisplayPort injection.
static void sendDisplayPortTestFrame(const uint8_t *payload, uint8_t size)
{
  uint8_t checksum = size ^ MSP_DISPLAYPORT;

  airUnitSerial.write('$');
  airUnitSerial.write('M');
  airUnitSerial.write('>');
  airUnitSerial.write(size);
  airUnitSerial.write(MSP_DISPLAYPORT);

  for (uint8_t i = 0; i < size; i++) {
    airUnitSerial.write(payload[i]);
    checksum ^= payload[i];
  }

  airUnitSerial.write(checksum);
}

static void sendDisplayPortTestWrite(uint8_t row, uint8_t col,
                                     uint8_t attribute, const char *text)
{
  if (!text) return;

  constexpr uint8_t MAX_TEXT_LEN = 30;
  uint8_t len = strlen(text);
  if (len > MAX_TEXT_LEN) len = MAX_TEXT_LEN;

  uint8_t payload[MAX_TEXT_LEN + 4];
  payload[0] = MSP_DP_WRITE_STRING;
  payload[1] = row;
  payload[2] = col;
  payload[3] = attribute;
  memcpy(&payload[4], text, len);

  sendDisplayPortTestFrame(payload, (uint8_t)(len + 4));

  Serial.printf("[TEST] DP WRITE > row=%u col=%u attr=0x%02X text=\"%.*s\"\n",
                row, col, attribute, len, text);
}

static void sendDisplayPortTestDraw()
{
  const uint8_t payload[] = { MSP_DP_DRAW_SCREEN };
  sendDisplayPortTestFrame(payload, sizeof(payload));

  Serial.println("[TEST] DP DRAW >");
}

static void sendRecordTest(uint32_t elapsedSeconds)
{
  constexpr uint8_t TEST_COL = 12;
  constexpr uint8_t TEST_ATTR = 0x00;
  constexpr uint8_t BATTERY_PERCENT = 85;
  constexpr uint32_t REMAINING_SECONDS = 1UL * 60UL * 60UL + 50UL * 60UL;

  char recordText[16];
  char batteryText[8];
  char remainingText[12];

  const uint32_t recordMinutes = elapsedSeconds / 60;
  const uint32_t recordSeconds = elapsedSeconds % 60;

  const uint32_t remainingSeconds =
    REMAINING_SECONDS > elapsedSeconds
      ? REMAINING_SECONDS - elapsedSeconds
      : 0;

  const uint32_t remainingHours = remainingSeconds / 3600;
  const uint32_t remainingMinutes = (remainingSeconds % 3600) / 60;

  snprintf(recordText, sizeof(recordText), "REC: %lu:%02lu",
           (unsigned long)recordMinutes, (unsigned long)recordSeconds);
  snprintf(batteryText, sizeof(batteryText), "%u%%", BATTERY_PERCENT);
  snprintf(remainingText, sizeof(remainingText), "%luH%02luM",
           (unsigned long)remainingHours, (unsigned long)remainingMinutes);

  sendDisplayPortTestWrite(0, TEST_COL, TEST_ATTR, recordText);
  sendDisplayPortTestWrite(1, TEST_COL, TEST_ATTR, batteryText);
  sendDisplayPortTestWrite(2, TEST_COL, TEST_ATTR, remainingText);
  sendDisplayPortTestWrite(3, TEST_COL, TEST_ATTR, "M1");
  sendDisplayPortTestDraw();
}

void setup()
{
  Serial.begin(115200);

  kissSerial.begin(MSP_BAUD, SERIAL_8N1, KISS_RX_PIN, KISS_TX_PIN);

  airUnitSerial.begin(
    MSP_BAUD,
    SERIAL_8N1,
    AIR_UNIT_RX_PIN,
    AIR_UNIT_TX_PIN
  );

  Serial.println();
  Serial.println("========================================");
  Serial.println("       MSPBridgeTest serial monitor");
  Serial.println("========================================");
  Serial.printf("Baud: %lu\n", (unsigned long)MSP_BAUD);
  Serial.printf("KISS UART1: RX=%d TX=%d\n", KISS_RX_PIN, KISS_TX_PIN);
  Serial.printf("Air Unit UART0: RX=%d TX=%d\n", AIR_UNIT_RX_PIN, AIR_UNIT_TX_PIN);
  Serial.println("Transparent serial transport active.");
  Serial.println("Complete MSP v1/v2 frames are logged.");
  Serial.println("TEST DisplayPort injection uses raw MSP '>' frames.");
  Serial.println();
}

void loop()
{
  static uint32_t lastRecordTest = 0;
  static uint32_t recordingStart = millis();

  while (kissSerial.available()) {
    const uint8_t b = kissSerial.read();
    airUnitSerial.write(b);
    logParsedFrame("FC -> AU: ", fcParser, b);
  }

  while (airUnitSerial.available()) {
    const uint8_t b = airUnitSerial.read();
    kissSerial.write(b);
    logParsedFrame("AU -> FC: ", airUnitParser, b);
  }

  if (millis() - lastRecordTest >= 1000) {
    lastRecordTest = millis();
    const uint32_t elapsedSeconds = (millis() - recordingStart) / 1000;
    sendRecordTest(elapsedSeconds);
  }
}
