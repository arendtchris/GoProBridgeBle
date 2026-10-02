// Arduino core APIs, Serial, timing and basic types.
#include <Arduino.h>

// Project-wide pin and baud-rate configuration.
#include "config.h"

// MSP class and frame/parser declarations.
#include "../src/msp.h"

// Include the MSP implementation directly because this is a standalone test sketch.
#include "../src/msp.cpp"

// Include AppSettings implementation for the standalone test build.
#include "../src/AppSettings.cpp"


// UART1: connection to the KISS flight controller.
HardwareSerial kissSerial(1);

// UART0: connection to the DJI Air Unit.
HardwareSerial airUnitSerial(0);

// Parses the byte stream coming from the KISS FC.
MspParser fcParser;

// Parses the byte stream coming from the Air Unit.
MspParser airUnitParser;

// Settings storage used by the MSP class.
AppSettings appSettings;

// MSP helper used to generate and send MSP/DisplayPort frames to the Air Unit.
MSP airUnitMsp(appSettings);


// Feed one byte into an MSP parser and print a frame when one is complete.
static void logParsedFrame(const char *label, MspParser &parser, uint8_t b)
{
  // Temporary object receiving the completed MSP frame.
  MspFrame frame;

  // The parser returns true only after a complete frame has been received.
  if (parser.feed(b, frame))
  {
    // Print direction, MSP version, command and payload size.
    Serial.printf(
      "%s frame: dir=%c version=%u cmd=0x%02X size=%u\n",
      label,
      frame.direction,
      frame.isV2 ? 2 : 1,
      frame.cmd,
      frame.size
    );
  }
}


// Generate and send the test OSD content to the DJI Air Unit.
static void sendRecordTest(uint32_t elapsedSeconds)
{
  // Start column for all test strings.
  constexpr uint8_t TEST_COL = 12;

  // DisplayPort text attribute: normal font/no special flags.
  constexpr uint8_t TEST_ATTR = 0x00;

  // Fixed test battery value.
  constexpr uint8_t BATTERY_PERCENT = 85;

  // Simulated total recording time available: 1 h 50 min.
  constexpr uint32_t REMAINING_SECONDS =
      1UL * 60UL * 60UL + 50UL * 60UL;


  // Buffers holding the text that will be sent to the Air Unit.
  char recordText[16];
  char batteryText[8];
  char remainingText[12];


  // Convert elapsed recording seconds into complete minutes.
  const uint32_t recordMinutes = elapsedSeconds / 60;

  // Get the remaining seconds inside the current minute.
  const uint32_t recordSeconds = elapsedSeconds % 60;


  // Calculate simulated remaining time.
  // Once the test time is exhausted, keep the value at zero.
  const uint32_t remainingSeconds =
      REMAINING_SECONDS > elapsedSeconds
        ? REMAINING_SECONDS - elapsedSeconds
        : 0;


  // Convert remaining seconds into hours.
  const uint32_t remainingHours = remainingSeconds / 3600;

  // Convert the remaining part into minutes.
  const uint32_t remainingMinutes =
      (remainingSeconds % 3600) / 60;


  // Build recording-time text, for example "REC: 3:24".
  snprintf(
    recordText,
    sizeof(recordText),
    "REC: %lu:%02lu",
    (unsigned long)recordMinutes,
    (unsigned long)recordSeconds
  );

  // Build battery text, for example "85%".
  snprintf(
    batteryText,
    sizeof(batteryText),
    "%u%%",
    BATTERY_PERCENT
  );

  // Build remaining-time text, for example "1H50M".
  snprintf(
    remainingText,
    sizeof(remainingText),
    "%luH%02luM",
    (unsigned long)remainingHours,
    (unsigned long)remainingMinutes
  );


  // Write recording time to DisplayPort row 0.
  airUnitMsp.sendDisplayPortWrite(
    0,
    TEST_COL,
    TEST_ATTR,
    recordText
  );

  // Write battery percentage to DisplayPort row 1.
  airUnitMsp.sendDisplayPortWrite(
    1,
    TEST_COL,
    TEST_ATTR,
    batteryText
  );

  // Write remaining time to DisplayPort row 2.
  airUnitMsp.sendDisplayPortWrite(
    2,
    TEST_COL,
    TEST_ATTR,
    remainingText
  );

  // Write the test camera identifier to DisplayPort row 3.
  airUnitMsp.sendDisplayPortWrite(
    3,
    TEST_COL,
    TEST_ATTR,
    "M1"
  );

  // Tell the Air Unit to render the accumulated DisplayPort screen.
  airUnitMsp.sendDisplayPortDraw();
}


// Initialisiert UARTs und MSP-Helfer und zeigt die Testkonfiguration an.
void setup()
{
  // USB serial port used for debugging.
  Serial.begin(115200);

  // Start the KISS FC UART with the configured MSP baud rate and pins.
  kissSerial.begin(
    MSP_BAUD,
    SERIAL_8N1,
    KISS_RX_PIN,
    KISS_TX_PIN
  );

  // Initialize application settings.
  appSettings.begin();

  // Start the Air Unit UART through the MSP helper.
  airUnitMsp.begin(
    airUnitSerial,
    AIR_UNIT_RX_PIN,
    AIR_UNIT_TX_PIN,
    MSP_BAUD
  );


  // Print a readable startup header.
  Serial.println();
  Serial.println("========================================");
  Serial.println("       MSPBridgeTest serial monitor");
  Serial.println("========================================");

  // Show the active MSP baud rate.
  Serial.printf(
    "Baud: %lu\n",
    (unsigned long)MSP_BAUD
  );

  // Show the KISS UART pin assignment.
  Serial.printf(
    "KISS UART1: RX=%d TX=%d\n",
    KISS_RX_PIN,
    KISS_TX_PIN
  );

  // Show the Air Unit UART pin assignment.
  Serial.printf(
    "Air Unit UART0: RX=%d TX=%d\n",
    AIR_UNIT_RX_PIN,
    AIR_UNIT_TX_PIN
  );

  // Confirm that transparent byte forwarding is enabled.
  Serial.println("Transparent serial transport active.");

  // Confirm that complete MSP frames will be logged.
  Serial.println("Complete MSP v1/v2 frames are logged.");

  // Explain that DisplayPort injection uses MSP V1 with '>' direction.
  Serial.println("TEST DisplayPort injection uses MSP V1 '>' frames.");

  // Finish the startup output with an empty line.
  Serial.println();
}


// Leitet beide seriellen Datenströme weiter und sendet periodisch Test-OSD.
void loop()
{
  // Timestamp of the last generated DisplayPort test.
  static uint32_t lastRecordTest = 0;

  // Timestamp at which the simulated recording started.
  static uint32_t recordingStart = millis();


  // ----------------------------------------------------------------
  // KISS FC -> DJI Air Unit
  // ----------------------------------------------------------------

  // Process every byte currently waiting from the KISS FC.
  while (kissSerial.available())
  {
    // Read one byte from the KISS FC.
    const uint8_t b = kissSerial.read();

    // Forward the exact same byte to the Air Unit.
    airUnitSerial.write(b);

    // Also feed the byte into the FC-side MSP parser for logging.
    logParsedFrame(
      "FC -> AU: ",
      fcParser,
      b
    );
  }


  // ----------------------------------------------------------------
  // DJI Air Unit -> KISS FC
  // ----------------------------------------------------------------

  // Process every byte currently waiting from the Air Unit.
  while (airUnitSerial.available())
  {
    // Read one byte from the Air Unit.
    const uint8_t b = airUnitSerial.read();

    // Forward the exact same byte back to the KISS FC.
    kissSerial.write(b);

    // Also feed the byte into the Air Unit-side MSP parser for logging.
    logParsedFrame(
      "AU -> FC: ",
      airUnitParser,
      b
    );
  }


  // ----------------------------------------------------------------
  // DisplayPort test
  // ----------------------------------------------------------------

  // Generate new OSD test data once every 1000 ms.
  if (millis() - lastRecordTest >= 1000)
  {
    // Remember when this test update was sent.
    lastRecordTest = millis();

    // Calculate simulated recording time in complete seconds.
    const uint32_t elapsedSeconds =
        (millis() - recordingStart) / 1000;

    // Send the four test strings and the final DRAW_SCREEN command.
    sendRecordTest(elapsedSeconds);
  }
}
