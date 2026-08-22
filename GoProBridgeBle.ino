/*
 * ESP32-C3 / C6  ↔  GoPro BLE  +  Betaflight MSP Bridge
 * -------------------------------------------------------
 * - NimBLE Client (GoPro FEA6)
 * - Bond-Store + connectBonded
 * - Auto-Reconnect
 * - Live-Status → Custom OSD
 * - MSP v1 + v2
 * - MSP_RC Kanal → GoPro Shutter (konfigurierbar)
 * - Serial + Web-Terminal (eigenes WS-Modul, ohne WebSerial)
 *
 * Libraries:
 *   AsyncTCP, ESPAsyncWebServer,
 *   ArduinoJson, NimBLE-Arduino
 */

#include "config.h"
#include "msp.h"
#include "Camera.h"
#include "CommandParser.h"
#include "WebTerminal.h"

HardwareSerial MSPSerial(1);  // UART1
MSP msp;
Camera camera;
CommandParser parser;
WebTerminal web;

// MSP_RC → Kanal extrahieren → Camera
void onMspFrame(const MspFrame& f) {
  if (f.cmd != 105 || !f.valid || f.size < 2) return;

  uint8_t channels = f.size / 2;
  if (MSP_RC_SHUTTER_CH >= channels) return;

  uint16_t val = f.payload[MSP_RC_SHUTTER_CH * 2] |
                 (f.payload[MSP_RC_SHUTTER_CH * 2 + 1] << 8);
  camera.applyRcShutter(val);
}

// ============================================================
//  Custom OSD mit echten GoPro-Werten
// ============================================================
void updateOsdFromCamera() {
  char line[20];

  if (camera.isEncoding()) {
    msp.sendCustomOsd(0, "REC ON");
  } else {
    msp.sendCustomOsd(0, "REC OFF");
  }

  snprintf(line, sizeof(line), "Bat %u%%", camera.getBatteryPercent());
  msp.sendCustomOsd(1, line);

  uint32_t sec = camera.getRemainingVideoSeconds();
  uint32_t mm  = sec / 60;
  uint32_t ss  = sec % 60;
  snprintf(line, sizeof(line), "Rem %02lu:%02lu", (unsigned long)mm, (unsigned long)ss);
  msp.sendCustomOsd(2, line);

  // Slot 3: RC-Kanal-Status oder Link
  if (!camera.isConnected()) {
    msp.sendCustomOsd(3, "No Link");
  } else if (camera.getLastRcShutterState() == 1) {
    snprintf(line, sizeof(line), "RC %u HI", camera.getLastRcValue());
    msp.sendCustomOsd(3, line);
  } else if (camera.getLastRcShutterState() == 0) {
    snprintf(line, sizeof(line), "RC %u LO", camera.getLastRcValue());
    msp.sendCustomOsd(3, line);
  } else {
    msp.sendCustomOsd(3, "Ready");
  }
}

// ============================================================
//  Gemeinsamer Command-Handler (USB-Serial + Web)
// ============================================================
void handleCommand(const String& cmd) {
  String c = cmd;
  c.trim();
  if (c.length() == 0) return;

  web.print("> ");
  web.println(c);
  parser.handle(camera, msp, c);
}

void setup() {
  Serial.begin(115200);
  delay(300);

  Serial.println();
  Serial.println("========================================");
  Serial.printf("  %s  GoPro + MSP Bridge\n", GO_PRO_BRIDGE);
  Serial.println("========================================");

  // Web-Terminal
  web.begin();
  web.onMessage(handleCommand);

  // BLE (alles in Camera)
  camera.begin();

  // MSP UART
  msp.begin(MSPSerial, MSP_RX_PIN, MSP_TX_PIN, MSP_BAUD);
  msp.onFrame(onMspFrame);

  delay(50);
  msp.sendV1(1);  // API_VERSION

  // GoPro: Bond → sonst Scan
  if (!camera.connectAuto(5000)) {
    web.println("!!! GoPro nicht verbunden – nur MSP + Web aktiv");
  } else {
    camera.printChannels();
  }

  web.printf("\nRC-Shutter: Kanal %u  HIGH>=%u  LOW<=%u\n",
             MSP_RC_SHUTTER_CH, MSP_RC_HIGH_THRESHOLD, MSP_RC_LOW_THRESHOLD);

  web.println("\nBereit. JSON über Serial oder Web-Terminal:");
  web.println("  {\"setting\":0,\"option\":1}   Shutter ON");
  web.println("  {\"setting\":0,\"option\":0}   Shutter OFF");
  web.println("  {\"setting\":0,\"option\":2}   Query Status");
  web.println("  {\"setting\":0,\"option\":5}   Bonds anzeigen");
  web.println("  {\"setting\":0,\"option\":6}   Alle Bonds löschen");
  web.println("  {\"setting\":0,\"option\":7,\"index\":0}  Bond löschen");
  web.println("  {\"setting\":0,\"option\":8}   Reconnect");
  web.println("  {\"setting\":0,\"option\":9}   Channels");
}

void loop() {
  msp.update();
  camera.update();
  web.update();

  // Periodisch MSP_RC anfordern (Antwort kommt über onMspFrame)
  static uint32_t lastRcPoll = 0;
  if (millis() - lastRcPoll >= MSP_RC_POLL_MS) {
    lastRcPoll = millis();
    msp.sendV1(105);  // MSP_RC
  }

  // USB-Serial
  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    handleCommand(cmd);
  }

  static uint32_t lastOsd = 0;
  if (millis() - lastOsd >= 1000) {
    lastOsd = millis();
    updateOsdFromCamera();
  }
}
