/**
 * GoProBridgeBle.ino – Haupt-Sketch
 *
 * ESP32-C3/C6 Bridge:
 *   GoPro BLE (Camera)  +  Betaflight MSP  +  Web BLE-Config
 *
 * Module:
 *   Camera        – BLE Client, Shutter, Status, Hardware-Info
 *   MSP           – UART MSP v1/v2, Custom OSD
 *   WebTerminal   – SoftAP, nur BLE-Config (bei Armed aus)
 *   User-Commands: Text Serial = Web
 *   AppLog        – Serial + optional Web-Spiegel
 *
 * Libraries: NimBLE-Arduino, AsyncTCP, ESPAsyncWebServer, ArduinoJson
 *
 * Arduino IDE → Tools → Partition Scheme:
 *   „Huge APP (3MB No OTA)“ oder „Minimal SPIFFS (1.9MB APP)“
 *   (default-Partition ist zu klein für NimBLE + WebServer)
 */

#include <Arduino.h>
#include <iterator>

#include "config.h"
#include "AppSettings.h"
#include "License.h"
#include "msp.h"
#include "Esp32CamBridge.h"
#include "WebTerminal.h"
#include "AppLog.h"
#include "esp_system.h"
#include <ArduinoJson.h>


// Runtime-Debug: true = BLE Notify/HEX + MSP Raw (kein #define)
bool appDebug = false;

HardwareSerial MSPSerial(1);  // UART1
MSP msp;
Esp32CamBridge bridge;
WebTerminal web;

AppSettings settings;
License license(settings);

static bool droneArmed = false;
static bool bridgeStarted = false;

void startBridge();  // nach handleUserCommand

void onMspFrame(const MspFrame& f) {
  if (!f.valid) return;

  // MSP_STATUS → Armed (WiFi SoftAP)
  if (msp.isStatusFrame(f)) {
    const bool armed = msp.isArmed(f);
    if (armed != droneArmed) {
      droneArmed = armed;
      if (droneArmed) {
        Serial.println("[MSP] ARMED → WiFi aus");
        web.stop();
      } else {
        Serial.println("[MSP] DISARMED → WiFi SoftAP an");
        web.begin();
      }
    }
    return;
  }

  // MSP_RC → Shutter (Kanal via msp.setRcChannel)
  uint16_t rcVal = 0;
  if (msp.isRcFrame(f) && msp.rcChannel(f, rcVal)) {
    bridge.applyRcShutter(rcVal);
    return;
  }

  // ----- GoPro Settings Bridge (kein Einfluss auf 101/105) -----

  // 0x4001 SET_SETTING: [id][len][value…]
  if (f.cmd == MSP2_GP_SET_SETTING) {
    if (f.size < 2) {
      msp.sendSetResult(0, 3, nullptr, 0);
      return;
    }
    const uint8_t id = f.payload[0];
    const uint8_t len = f.payload[1];
    if (len == 0 || (uint16_t)(2 + len) > f.size) {
      msp.sendSetResult(id, 3, nullptr, 0);
      return;
    }
    if (!bridge.isConnected()) {
      msp.sendSetResult(id, 2, nullptr, 0);
      return;
    }
    uint8_t st = 2;
    const uint8_t* val = &f.payload[2];
    bridge.setSetting(id, val, len, &st, 3000);
    msp.sendSetResult(id, st, val, len);
    Serial.printf("[MSP] SET setting=0x%02X len=%u → status=%u\n", id, len, st);
    return;
  }

  // 0x4003 GET_SETTINGS → query + 0x4004 REPORT
  if (f.cmd == MSP2_GP_GET_SETTINGS) {
    if (!bridge.isConnected()) {
      // leerer Report
      uint8_t z = 0;
      msp.sendV2(MSP2_GP_SETTINGS_REPORT, &z, 1);
      return;
    }
    bridge.querySettings();
    // kurz warten bis Notify (settingsQueryReceived / Werte)
    uint32_t t0 = millis();
    while (millis() - t0 < 1500) {
      delay(20);
      // Werte kommen asynchron; 1.5s reichen meist
      if (bridge.camera().getVideoResolution() != 0 || bridge.camera().getFramesPerSecond() != 0)
        break;
    }
    msp.sendSettingsReport(bridge.camera().getVideoResolution(),
                           bridge.camera().getFramesPerSecond());
    Serial.printf("[MSP] GET_SETTINGS → Res=%u FPS=%u\n",
                  bridge.camera().getVideoResolution(), bridge.camera().getFramesPerSecond());
    return;
  }
}

void updateOsdFromCamera() {
  if (!bridge.isConnected()) {
    msp.sendCustomOsd(0, "OFFLINE");
    return;
  }

  char line[32];

  bridge.camera().getCustomOsdMsg1(line, sizeof(line));
  msp.sendCustomOsd(0, line);

  bridge.camera().getCustomOsdMsg2(line, sizeof(line));
  msp.sendCustomOsd(1, line);

  bridge.camera().getCustomOsdMsg3(line, sizeof(line));
  msp.sendCustomOsd(2, line);

  bridge.camera().getCustomOsdMsg4(line, sizeof(line));
  msp.sendCustomOsd(3, line);
}



// Serial + Web: gleiche Text-Befehle
void checkLicense( String cmd) {

  StaticJsonDocument<8192> jsonDoc;
  cmd.trim();
  deserializeJson(jsonDoc, cmd);

  if (cmd.length() == 0) return;

  if (license.activate(jsonDoc["hash"])) {
    if (!bridgeStarted) startBridge();
  }
}



// Serial + Web: gleiche Text-Befehle
void handleUserCommand(const String& cmd) {
  String c = cmd;
  c.trim();
  if (c.length() == 0) return;

  Serial.print("> ");
  Serial.println(c);


  if (c.equalsIgnoreCase("device") || c.equalsIgnoreCase("deviceid")) {
    license.printStatus();
    return;
  }

  if (!license.isActive()) {
    AppLog::println("Nicht lizenziert. LICENSE:<hash> oder device");
    return;
  }

  if (c.equalsIgnoreCase("bonds") || c.equalsIgnoreCase("5")) {
    bridge.printBonds();
    return;
  }
  if (c.equalsIgnoreCase("clear") || c.equalsIgnoreCase("6")) {
    bridge.deleteAllBonds();
    AppLog::println("Alle Bonds gelöscht");
    return;
  }
  if (c.equalsIgnoreCase("channels") || c.equalsIgnoreCase("9")) {
    if (!bridge.isConnected()) {
      AppLog::println("Nicht verbunden");
      return;
    }
    bridge.printChannels();
    return;
  }
  if (c.equalsIgnoreCase("reconnect") || c.equalsIgnoreCase("8")) {
    AppLog::println("Reconnect (bis 10s)…");
    bridge.disconnect();
    delay(300);
    if (bridge.connectAuto(8000)) {
      AppLog::printf("GoPro verbunden  Name=\"%s\"  Enc=%s\n",
                     bridge.getLastPeerName().empty() ? "-" : bridge.getLastPeerName().c_str(),
                     bridge.isEncrypted() ? "ja" : "nein");
    } else {
      AppLog::println("Connect fehlgeschlagen – scan / Pairing?");
    }
    return;
  }

  // Connect über Bond-Store: "bonded" / "bond" = alle, "bonded 0" = Index
  if (c.equalsIgnoreCase("bonded") || c.equalsIgnoreCase("bond") || c.equalsIgnoreCase("connect bonded") || c.equalsIgnoreCase("connect bond")) {
    AppLog::println("Connect bonded (alle Indices)…");
    bridge.disconnect();
    delay(300);
    if (bridge.connectBondedTryAll()) {
      AppLog::printf("GoPro verbunden  Name=\"%s\"  Enc=%s\n",
                     bridge.getLastPeerName().empty() ? "-" : bridge.getLastPeerName().c_str(),
                     bridge.isEncrypted() ? "ja" : "nein");
    } else {
      AppLog::println("Bond-Connect fehlgeschlagen – bonds / scan?");
    }
    return;
  }
  {
    String low = c;
    low.toLowerCase();
    if (low.startsWith("bonded ") || low.startsWith("bond ")) {
      int sp = c.indexOf(' ');
      int idx = c.substring(sp + 1).toInt();
      if (idx < 0 || idx >= bridge.getNumBonds()) {
        AppLog::printf("Index 0…%d erwartet (bonds zeigt Liste)\n",
                       bridge.getNumBonds() > 0 ? bridge.getNumBonds() - 1 : 0);
        return;
      }
      AppLog::printf("Connect bonded [%d]…\n", idx);
      bridge.disconnect();
      delay(300);
      if (bridge.connectBonded(idx)) {
        AppLog::printf("GoPro verbunden  Name=\"%s\"  Enc=%s\n",
                       bridge.getLastPeerName().empty() ? "-" : bridge.getLastPeerName().c_str(),
                       bridge.isEncrypted() ? "ja" : "nein");
      } else {
        AppLog::println("Bond-Connect fehlgeschlagen");
      }
      return;
    }
  }

  if (c.equalsIgnoreCase("scan")) {
    AppLog::println("Scan 8s (FEA6 oder Name GoPro)…");
    if (!bridge.scan(8000)) {
      return;
    }
    AppLog::println("Gefunden, verbinde…");
    if (bridge.connect()) {
      AppLog::printf("GoPro verbunden  Name=\"%s\"  Enc=%s\n",
                     bridge.getLastPeerName().empty() ? "-" : bridge.getLastPeerName().c_str(),
                     bridge.isEncrypted() ? "ja" : "nein");
    } else {
      AppLog::println("Connect/GATT fehlgeschlagen – erneut scan");
    }
    return;
  }
  // Nur gecachte Werte – queryStatus läuft periodisch in bridge.update()
  if (c.equalsIgnoreCase("status") || c.equalsIgnoreCase("2")) {
    AppLog::printf("Link: %s  Enc: %s\n",
                   bridge.isConnected() ? "ja" : "nein",
                   bridge.isEncrypted() ? "ja" : "nein");
    if (bridge.isConnected()) {
      AppLog::printf("Bat %u%%  Rec %s\n",
                     bridge.camera().getBatteryPercent(),
                     bridge.camera().isEncoding() ? "ON" : "OFF");
    }
    return;
  }
  if (c.equalsIgnoreCase("hw") || c.equalsIgnoreCase("info") || c.equalsIgnoreCase("10") || c.equalsIgnoreCase("hardware")) {
    if (!bridge.isConnected()) {
      AppLog::println("Nicht verbunden");
      return;
    }
    bridge.queryHardwareInfo();
    return;
  }
  // Aufnahme Start / Stop
  if (c.equalsIgnoreCase("rec") || c.equalsIgnoreCase("record") || c.equalsIgnoreCase("start") || c.equalsIgnoreCase("1")) {
    if (!bridge.isConnected()) {
      AppLog::println("Nicht verbunden – kein REC");
      return;
    }
    AppLog::println(">>> REC START");
    bool ok = bridge.shutter(true);
    AppLog::println(ok ? "Shutter ON OK" : "Shutter ON FAILED");
    return;
  }
  if (c.equalsIgnoreCase("stop") || c.equalsIgnoreCase("0")) {
    if (!bridge.isConnected()) {
      AppLog::println("Nicht verbunden – kein STOP");
      return;
    }
    AppLog::println(">>> REC STOP");
    bool ok = bridge.shutter(false);
    AppLog::println(ok ? "Shutter OFF OK" : "Shutter OFF FAILED");
    return;
  }

  // AUX / RC-Kanal für Recording (0-basiert: 4=AUX1, 5=AUX2, …)
  if (c.equalsIgnoreCase("aux") || c.equalsIgnoreCase("channel")) {
    AppLog::printf("RC Shutter-Kanal: %u  (0=Roll … 4=AUX1, 5=AUX2)\n",
                   (unsigned)settings.getRcShutterChannel());
    AppLog::println("Setzen: aux <n>   z.B. aux 5");
    return;
  }
  if (c.startsWith("aux ") || c.startsWith("AUX ") || c.startsWith("channel ") || c.startsWith("CHANNEL ")) {
    int sp = c.indexOf(' ');
    int n = c.substring(sp + 1).toInt();
    if (n < 0 || n > 15) {
      AppLog::println("Kanal 0…15 erwartet");
      return;
    }
    settings.setRcShutterChannel((uint8_t)n);
    msp.setRcChannel(settings.getRcShutterChannel());
    AppLog::printf("RC Shutter-Kanal jetzt: %u (gespeichert)\n", (unsigned)settings.getRcShutterChannel());
    return;
  }
  if (c.equalsIgnoreCase("osd")) {
    AppLog::println("--- OSD ---");
    if (!bridge.isConnected()) {
      AppLog::println("  MSG1: OFFLINE");
      return;
    }
    char line[32];
    bridge.camera().getCustomOsdMsg1(line, sizeof(line));
    AppLog::printf("  MSG1: %s\n", line);
    bridge.camera().getCustomOsdMsg2(line, sizeof(line));
    AppLog::printf("  MSG2: %s\n", line);
    bridge.camera().getCustomOsdMsg3(line, sizeof(line));
    AppLog::printf("  MSG3: %s\n", line);
    bridge.camera().getCustomOsdMsg4(line, sizeof(line));
    AppLog::printf("  MSG4: %s\n", line);
    return;
  }
  if (c.equalsIgnoreCase("help") || c.equalsIgnoreCase("?")) {

    AppLog::println("Befehle (Serial = Web):");
    AppLog::println("  rec | start | 1  Aufnahme START");
    AppLog::println("  stop | 0         Aufnahme STOP");
    AppLog::println("  bonds | 5        Bonds + Name");
    AppLog::println("  bonded | bond    Connect alle Bonds");
    AppLog::println("  bonded <n>       Connect Bond-Index n");
    AppLog::println("  clear | 6        Alle Bonds löschen");
    AppLog::println("  reconnect | 8    Neu verbinden");
    AppLog::println("  channels | 9     Characteristics");
    AppLog::println("  scan             Scan + Connect");
    AppLog::println("  aux | aux <n>    RC-Kanal anzeigen/setzen");
    AppLog::println("  status | 2       Status (Akku/Rec)");
    AppLog::println("  hw | info | 10   Hardware-Info");
    AppLog::println("  osd              OSD-Zeilen anzeigen");
    AppLog::println("  device           Device-ID / Lizenzstatus");
    AppLog::println("  LICENSE:<hash>   Lizenz aktivieren");
    AppLog::println("  help             Diese Hilfe");
    return;
  }

  AppLog::println("Unbekannt. Tippe: help");
}

void startBridge() {
  if (bridgeStarted) return;
  bridgeStarted = true;

  web.begin();
  web.onMessage(handleUserCommand);
  AppLog::setWeb(&web);

  bridge.begin();
  bridge.setDebug(appDebug);

  msp.begin(MSPSerial, MSP_RX_PIN, MSP_TX_PIN, MSP_BAUD);
  msp.setRcChannel(settings.getRcShutterChannel());
  msp.setDebug(appDebug);
  msp.setRawDump(appDebug);
  msp.onFrame(onMspFrame);

  delay(50);
  msp.sendV1(1);  // API_VERSION

  if (!bridge.connectAuto(5000)) {
    Serial.println("!!! GoPro nicht verbunden – MSP aktiv, BLE-Config über Web");
  }

  Serial.printf("\nRC-Shutter: Kanal %u  HIGH>=%u  LOW<=%u\n",
                settings.getRcShutterChannel(), MSP_RC_HIGH_THRESHOLD, MSP_RC_LOW_THRESHOLD);
  Serial.println("\nSerial + Web: gleiche Text-Befehle (help)");
  Serial.println("Web-Terminal: gleiche Befehle wie Serial");
  Serial.print("Web URL: http://");
  Serial.println(web.localIP());
}

void setup() {
  Serial.begin(115200);
  delay(300);
  settings.begin();
  // RC-Kanal aus NVS

  Serial.println();
  Serial.println("========================================");
  Serial.printf("  %s  GoPro + MSP Bridge\n", GO_PRO_BRIDGE);
  Serial.println("========================================");
  Serial.print(F("Device ID: "));
  Serial.println(license.deviceId());

  license.check();

  if (license.isActive()) {
    startBridge();
  } else {
    Serial.println(F("Waiting for LICENSE:<hash> (or factory whitelist)…"));
  }
}

void loop() {
  if (!license.isActive()) {
    if (Serial.available()) {
      String cmd = Serial.readStringUntil('\n');
      checkLicense(cmd);
    }
    delay(10);
    return;
  }

  msp.update();
  bridge.update();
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
    handleUserCommand(cmd);
  }

  static uint32_t lastOsd = 0;
  if (millis() - lastOsd >= 1000) {
    lastOsd = millis();
    updateOsdFromCamera();
  }
}
