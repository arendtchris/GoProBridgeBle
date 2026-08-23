/*
 * ESP32-C3 / C6  ↔  GoPro BLE  +  Betaflight MSP Bridge
 * -------------------------------------------------------
 * - NimBLE Client (GoPro FEA6)
 * - Bond-Store + connectBonded / connectAuto
 * - Auto-Reconnect, Live-Status → Custom OSD
 * - MSP v1 + v2, MSP_RC → GoPro Shutter
 * - USB-Serial: alle Befehle
 * - Web-Terminal: nur BLE-Konfiguration (Bonds, Connect, Channels)
 *
 * Libraries: AsyncTCP, ESPAsyncWebServer, ArduinoJson, NimBLE-Arduino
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

static bool droneArmed = false;

// MSP_STATUS (101): flightModeFlags Bit0 = ARMED (Betaflight)
static void handleMspStatus(const MspFrame& f) {
  if (f.size < 7) return;

  // payload: cycleTime(2) i2cErr(2) sensor(2) flags(1 oder 4) …
  // BF: ab Offset 6 oft uint32 flags; mindestens 1 Byte flags
  uint32_t flags = f.payload[6];
  if (f.size >= 10) {
    flags = (uint32_t)f.payload[6] |
            ((uint32_t)f.payload[7] << 8) |
            ((uint32_t)f.payload[8] << 16) |
            ((uint32_t)f.payload[9] << 24);
  }

  bool armed = (flags & 0x01) != 0;
  if (armed == droneArmed) return;
  droneArmed = armed;

  if (droneArmed) {
    Serial.println("[MSP] ARMED → WiFi aus");
    web.stop();
  } else {
    Serial.println("[MSP] DISARMED → WiFi SoftAP an");
    web.begin();
  }
}

void onMspFrame(const MspFrame& f) {
  if (!f.valid) return;

  // MSP_STATUS → Armed
  if (f.cmd == 101) {
    handleMspStatus(f);
    return;
  }

  // MSP_RC → Camera Shutter
  if (f.cmd == 105 && f.size >= 2) {
    uint8_t channels = f.size / 2;
    if (MSP_RC_SHUTTER_CH >= channels) return;
    uint16_t val = f.payload[MSP_RC_SHUTTER_CH * 2] |
                   (f.payload[MSP_RC_SHUTTER_CH * 2 + 1] << 8);
    camera.applyRcShutter(val);
  }
}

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

// USB-Serial: alle JSON-Befehle
void handleSerialCommand(const String& cmd) {
  String c = cmd;
  c.trim();
  if (c.length() == 0) return;
  Serial.print("> ");
  Serial.println(c);
  parser.handle(camera, msp, c);
}

// Web: nur BLE-Konfiguration (Bonds / Connect / Channels)
void handleBleConfigCommand(const String& cmd) {
  String c = cmd;
  c.trim();
  if (c.length() == 0) return;

  // Einfache Text-Befehle (ohne JSON)
  if (c.equalsIgnoreCase("bonds") || c.equalsIgnoreCase("5")) {
    camera.printBonds();
    web.println("Bonds ausgegeben (siehe Serial / Log)");
    return;
  }
  if (c.equalsIgnoreCase("clear") || c.equalsIgnoreCase("6")) {
    camera.deleteAllBonds();
    web.println("Alle Bonds gelöscht");
    return;
  }
  if (c.equalsIgnoreCase("channels") || c.equalsIgnoreCase("9")) {
    camera.printChannels();
    web.println("Channels ausgegeben (siehe Serial)");
    return;
  }
  if (c.equalsIgnoreCase("reconnect") || c.equalsIgnoreCase("8")) {
    web.println("Reconnect…");
    camera.disconnect();
    delay(200);
    if (camera.connectAuto(4000)) {
      web.println("GoPro verbunden");
      camera.printChannels();
    } else {
      web.println("Connect fehlgeschlagen");
    }
    return;
  }
  if (c.equalsIgnoreCase("scan")) {
    web.println("Scan…");
    if (camera.scan(5000) && camera.connect()) {
      web.println("GoPro verbunden");
    } else {
      web.println("Keine GoPro gefunden");
    }
    return;
  }
  if (c.equalsIgnoreCase("status") || c.equalsIgnoreCase("2")) {
    if (camera.isConnected()) {
      camera.queryStatus();
      web.printf("Bat %u%%  Enc %s\n",
                 camera.getBatteryPercent(),
                 camera.isEncoding() ? "ON" : "OFF");
    } else {
      web.println("Nicht verbunden");
    }
    return;
  }
  if (c.equalsIgnoreCase("help") || c.equalsIgnoreCase("?")) {
    web.println("BLE-Config Befehle:");
    web.println("  bonds | 5       Bonds anzeigen");
    web.println("  clear | 6       Alle Bonds löschen");
    web.println("  reconnect | 8   Neu verbinden");
    web.println("  channels | 9    Characteristics");
    web.println("  scan            Scan + Connect");
    web.println("  status | 2      Status abfragen");
    web.println("  help            Diese Hilfe");
    web.println("Oder JSON: {\"setting\":0,\"option\":5}");
    return;
  }

  // JSON nur für BLE-relevante System-Optionen (5–9)
  if (c.startsWith("{")) {
    // grob option prüfen – Parser macht den Rest; Shutter/MSP über Web blocken
    if (c.indexOf("\"option\":0") >= 0 || c.indexOf("\"option\":1") >= 0 ||
        c.indexOf("\"option\":3") >= 0 || c.indexOf("\"option\":4") >= 0) {
      web.println("Shutter/MSP nur über USB-Serial");
      return;
    }
    Serial.print("[Web BLE] ");
    Serial.println(c);
    parser.handle(camera, msp, c);
    web.println("OK (Details auf Serial)");
    return;
  }

  web.println("Unbekannt. Tippe: help");
}

void setup() {
  Serial.begin(115200);
  delay(300);

  Serial.println();
  Serial.println("========================================");
  Serial.printf("  %s  GoPro + MSP Bridge\n", GO_PRO_BRIDGE);
  Serial.println("========================================");

  // Web nur BLE-Config
  web.begin();
  web.onMessage(handleBleConfigCommand);

  camera.begin();

  msp.begin(MSPSerial, MSP_RX_PIN, MSP_TX_PIN, MSP_BAUD);
  msp.onFrame(onMspFrame);

  delay(50);
  msp.sendV1(1);  // API_VERSION

  if (!camera.connectAuto(5000)) {
    Serial.println("!!! GoPro nicht verbunden – MSP aktiv, BLE-Config über Web");
  } else {
    camera.printChannels();
  }

  Serial.printf("\nRC-Shutter: Kanal %u  HIGH>=%u  LOW<=%u\n", MSP_RC_SHUTTER_CH, MSP_RC_HIGH_THRESHOLD, MSP_RC_LOW_THRESHOLD);
  Serial.println("\nUSB-Serial: alle JSON-Befehle");
  Serial.println("Web-Terminal: nur BLE-Config (bonds, clear, reconnect, scan, help)");
  Serial.print("Web URL: http://");
  Serial.println(web.localIP());
}

void loop() {
  msp.update();
  camera.update();
  web.update();

  static uint32_t lastRcPoll = 0;
  if (millis() - lastRcPoll >= MSP_RC_POLL_MS) {
    lastRcPoll = millis();
    msp.sendV1(105);  // MSP_RC
  }

  static uint32_t lastStatusPoll = 0;
  if (millis() - lastStatusPoll >= MSP_STATUS_POLL_MS) {
    lastStatusPoll = millis();
    msp.sendV1(101);  // MSP_STATUS (Armed)
  }

  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    handleSerialCommand(cmd);
  }

  static uint32_t lastOsd = 0;
  if (millis() - lastOsd >= 1000) {
    lastOsd = millis();
    updateOsdFromCamera();
  }
}
