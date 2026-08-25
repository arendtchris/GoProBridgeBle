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
 *   CommandParser – JSON über USB-Serial
 *   AppLog        – Serial + optional Web-Spiegel
 *
 * Libraries: NimBLE-Arduino, AsyncTCP, ESPAsyncWebServer, ArduinoJson
 *
 * Arduino IDE → Tools → Partition Scheme:
 *   „Huge APP (3MB No OTA)“ oder „Minimal SPIFFS (1.9MB APP)“
 *   (default-Partition ist zu klein für NimBLE + WebServer)
 */

#include "config.h"
#include "msp.h"
#include "Camera.h"
#include "CommandParser.h"
#include "WebTerminal.h"
#include "AppLog.h"

// Runtime-Debug: true = BLE Notify/HEX + MSP Raw (kein #define)
bool appDebug = false;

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

// MSP2 GoPro Settings: SET_RESULT an FC
static void mspSendSetResult(uint8_t settingId, uint8_t status,
                             const uint8_t* value, uint8_t valueLen) {
  uint8_t pl[20];
  if (valueLen > 16) valueLen = 16;
  pl[0] = settingId;
  pl[1] = status;
  pl[2] = valueLen;
  if (value && valueLen) memcpy(&pl[3], value, valueLen);
  msp.sendV2(MSP2_GP_SET_RESULT, pl, (uint16_t)(3 + valueLen));
}

// MSP2 GoPro Settings: REPORT (Res + FPS) an FC
static void mspSendSettingsReport() {
  uint8_t pl[16];
  uint8_t n = 0;
  pl[n++] = 2;  // count
  // Setting 2 Resolution
  pl[n++] = 0x02;
  pl[n++] = 1;
  pl[n++] = camera.getVideoResolution();
  // Setting 3 FPS
  pl[n++] = 0x03;
  pl[n++] = 1;
  pl[n++] = camera.getFramesPerSecond();
  msp.sendV2(MSP2_GP_SETTINGS_REPORT, pl, n);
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
    return;
  }

  // ----- GoPro Settings Bridge (kein Einfluss auf 101/105) -----

  // 0x4001 SET_SETTING: [id][len][value…]
  if (f.cmd == MSP2_GP_SET_SETTING) {
    if (f.size < 2) {
      mspSendSetResult(0, 3, nullptr, 0);
      return;
    }
    const uint8_t id  = f.payload[0];
    const uint8_t len = f.payload[1];
    if (len == 0 || (uint16_t)(2 + len) > f.size) {
      mspSendSetResult(id, 3, nullptr, 0);
      return;
    }
    if (!camera.isConnected()) {
      mspSendSetResult(id, 2, nullptr, 0);
      return;
    }
    uint8_t st = 2;
    const uint8_t* val = &f.payload[2];
    camera.setSetting(id, val, len, &st, 3000);
    mspSendSetResult(id, st, val, len);
    Serial.printf("[MSP] SET setting=0x%02X len=%u → status=%u\n", id, len, st);
    return;
  }

  // 0x4003 GET_SETTINGS → query + 0x4004 REPORT
  if (f.cmd == MSP2_GP_GET_SETTINGS) {
    if (!camera.isConnected()) {
      // leerer Report
      uint8_t z = 0;
      msp.sendV2(MSP2_GP_SETTINGS_REPORT, &z, 1);
      return;
    }
    camera.querySettings();
    // kurz warten bis Notify (settingsQueryReceived / Werte)
    uint32_t t0 = millis();
    while (millis() - t0 < 1500) {
      delay(20);
      // Werte kommen asynchron; 1.5s reichen meist
      if (camera.getVideoResolution() != 0 || camera.getFramesPerSecond() != 0)
        break;
    }
    mspSendSettingsReport();
    Serial.printf("[MSP] GET_SETTINGS → Res=%u FPS=%u\n",
                  camera.getVideoResolution(), camera.getFramesPerSecond());
    return;
  }
}

void updateOsdFromCamera() {
  char line[20];

  const bool enc = camera.isEncoding();
  const uint8_t bat = camera.getBatteryPercent();
  const uint8_t bars = camera.getBatteryBars();
  const bool busy = camera.isSystemBusy();
  const uint32_t remSec = camera.getRemainingVideoSeconds();
  const uint32_t encSec = camera.getEncodingDurationSeconds();
  const uint32_t sdKb = camera.getSdRemaining();  // Status 54: KB
  const uint32_t sdCapKb = camera.getSdCapacity(); // Status 117: KB
  const uint32_t sdMb = sdKb / 1024;
  const uint32_t sdCapMb = sdCapKb / 1024;
  const bool link = camera.isConnected();
  const int8_t rcSt = camera.getLastRcShutterState();
  const uint16_t rcVal = camera.getLastRcValue();
  const char* res = camera.videoResolutionLabel();
  const char* fps = camera.framesPerSecondLabel();

  // Serial: alle Werte (Test)
  Serial.println(F("--- OSD/Status ---"));
  Serial.printf("  Link=%s Enc=%s Busy=%s\n",
                link ? "ja" : "nein",
                enc ? "ON" : "OFF",
                busy ? "ja" : "nein");
  Serial.printf("  Bat=%u%% Bars=%u\n", bat, bars);
  Serial.printf("  EncDur=%lus  RemVideo=%lus\n",
                (unsigned long)encSec, (unsigned long)remSec);
  Serial.printf("  SD free=%lu KB (%lu MB)  cap=%lu KB (%lu MB)\n",
                (unsigned long)sdKb, (unsigned long)sdMb,
                (unsigned long)sdCapKb, (unsigned long)sdCapMb);
  Serial.printf("  Res=%s (id %u)  FPS=%s (id %u)\n",
                res, camera.getVideoResolution(),
                fps, camera.getFramesPerSecond());
  Serial.printf("  RC state=%d val=%u\n", (int)rcSt, rcVal);

  // OSD Custom Msg 0…3
  if (enc) {
    uint32_t mm = encSec / 60, ss = encSec % 60;
    snprintf(line, sizeof(line), "REC %02lu:%02lu", (unsigned long)mm, (unsigned long)ss);
  } else {
    snprintf(line, sizeof(line), "REC OFF");
  }
  msp.sendCustomOsd(0, line);

  snprintf(line, sizeof(line), "Bat%u%% B%u", bat, bars);
  msp.sendCustomOsd(1, line);

  snprintf(line, sizeof(line), "%s/%sfps", res, fps);
  msp.sendCustomOsd(2, line);

  if (!link) {
    snprintf(line, sizeof(line), "NoLink");
  } else if (sdMb > 0) {
    snprintf(line, sizeof(line), "SD %luMB", (unsigned long)sdMb);
  } else if (sdCapMb > 0) {
    snprintf(line, sizeof(line), "SDcap%luMB", (unsigned long)sdCapMb);
  } else if (rcSt == 1) {
    snprintf(line, sizeof(line), "RC%u HI", rcVal);
  } else if (rcSt == 0) {
    snprintf(line, sizeof(line), "RC%u LO", rcVal);
  } else {
    uint32_t mm = remSec / 60, ss = remSec % 60;
    snprintf(line, sizeof(line), "Rem %02lu:%02lu", (unsigned long)mm, (unsigned long)ss);
  }
  msp.sendCustomOsd(3, line);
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
    return;
  }
  if (c.equalsIgnoreCase("clear") || c.equalsIgnoreCase("6")) {
    camera.deleteAllBonds();
    AppLog::println("Alle Bonds gelöscht");
    return;
  }
  if (c.equalsIgnoreCase("channels") || c.equalsIgnoreCase("9")) {
    if (!camera.isConnected()) {
      AppLog::println("Nicht verbunden");
      return;
    }
    camera.printChannels();
    return;
  }
  if (c.equalsIgnoreCase("reconnect") || c.equalsIgnoreCase("8")) {
    AppLog::println("Reconnect (bis 10s)…");
    camera.disconnect();
    delay(300);
    if (camera.connectAuto(8000)) {
      AppLog::printf("GoPro verbunden  Name=\"%s\"  Enc=%s\n",
                     camera.getLastPeerName().empty() ? "-" : camera.getLastPeerName().c_str(),
                     camera.isEncrypted() ? "ja" : "nein");
    } else {
      AppLog::println("Connect fehlgeschlagen – scan / Pairing?");
    }
    return;
  }
  if (c.equalsIgnoreCase("scan")) {
    AppLog::println("Scan 8s (FEA6 oder Name GoPro)…");
    if (!camera.scan(8000)) {
      return;
    }
    AppLog::println("Gefunden, verbinde…");
    if (camera.connect()) {
      AppLog::printf("GoPro verbunden  Name=\"%s\"  Enc=%s\n",
                     camera.getLastPeerName().empty() ? "-" : camera.getLastPeerName().c_str(),
                     camera.isEncrypted() ? "ja" : "nein");
    } else {
      AppLog::println("Connect/GATT fehlgeschlagen – erneut scan");
    }
    return;
  }
  // Nur gecachte Werte – queryStatus läuft periodisch in camera.update()
  if (c.equalsIgnoreCase("status") || c.equalsIgnoreCase("2")) {
    AppLog::printf("Link: %s  Enc: %s\n",
                   camera.isConnected() ? "ja" : "nein",
                   camera.isEncrypted() ? "ja" : "nein");
    if (camera.isConnected()) {
      AppLog::printf("Bat %u%%  Rec %s\n",
                     camera.getBatteryPercent(),
                     camera.isEncoding() ? "ON" : "OFF");
    }
    return;
  }
  if (c.equalsIgnoreCase("hw") || c.equalsIgnoreCase("info") ||
      c.equalsIgnoreCase("10") || c.equalsIgnoreCase("hardware")) {
    if (!camera.isConnected()) {
      AppLog::println("Nicht verbunden");
      return;
    }
    camera.queryHardwareInfo();
    return;
  }
  // Aufnahme Start / Stop
  if (c.equalsIgnoreCase("rec") || c.equalsIgnoreCase("record") ||
      c.equalsIgnoreCase("start") || c.equalsIgnoreCase("1")) {
    if (!camera.isConnected()) {
      AppLog::println("Nicht verbunden – kein REC");
      return;
    }
    AppLog::println(">>> REC START");
    bool ok = camera.shutter(true);
    AppLog::println(ok ? "Shutter ON OK" : "Shutter ON FAILED");
    return;
  }
  if (c.equalsIgnoreCase("stop") || c.equalsIgnoreCase("0")) {
    if (!camera.isConnected()) {
      AppLog::println("Nicht verbunden – kein STOP");
      return;
    }
    AppLog::println(">>> REC STOP");
    bool ok = camera.shutter(false);
    AppLog::println(ok ? "Shutter OFF OK" : "Shutter OFF FAILED");
    return;
  }
  if (c.equalsIgnoreCase("help") || c.equalsIgnoreCase("?")) {
    AppLog::println("Web-Befehle:");
    AppLog::println("  rec | start | 1  Aufnahme START");
    AppLog::println("  stop | 0         Aufnahme STOP");
    AppLog::println("  bonds | 5        Bonds + Name");
    AppLog::println("  clear | 6        Alle Bonds löschen");
    AppLog::println("  reconnect | 8    Neu verbinden");
    AppLog::println("  channels | 9     Characteristics");
    AppLog::println("  scan             Scan + Connect");
    AppLog::println("  status | 2       Status (Akku/Rec)");
    AppLog::println("  hw | info | 10   Hardware-Info");
    AppLog::println("  help             Diese Hilfe");
    return;
  }

  // JSON: Shutter (0/1) und BLE-Optionen erlaubt; MSP 3/4 nur Serial
  if (c.startsWith("{")) {
    if (c.indexOf("\"option\":3") >= 0 || c.indexOf("\"option\":4") >= 0) {
      AppLog::println("MSP-Befehle nur über USB-Serial");
      return;
    }
    AppLog::printf("[Web] %s\n", c.c_str());
    parser.handle(camera, msp, c);
    AppLog::println("OK");
    return;
  }

  AppLog::println("Unbekannt. Tippe: help");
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
  AppLog::setWeb(&web);

  camera.begin();
  camera.setDebug(appDebug);

  msp.begin(MSPSerial, MSP_RX_PIN, MSP_TX_PIN, MSP_BAUD);
  msp.setDebug(appDebug);
  msp.setRawDump(appDebug);
  msp.onFrame(onMspFrame);

  delay(50);
  msp.sendV1(1);  // API_VERSION

  if (!camera.connectAuto(5000)) {
    Serial.println("!!! GoPro nicht verbunden – MSP aktiv, BLE-Config über Web");
  } else {
    camera.printChannels();
  }

  Serial.printf("\nRC-Shutter: Kanal %u  HIGH>=%u  LOW<=%u\n",
                MSP_RC_SHUTTER_CH, MSP_RC_HIGH_THRESHOLD, MSP_RC_LOW_THRESHOLD);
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
