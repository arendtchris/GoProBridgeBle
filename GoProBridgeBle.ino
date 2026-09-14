/**
 * GoProBridgeBle.ino – Haupt-Sketch
 * ESP32-C3/C6 Bridge: GoPro BLE + Betaflight MSP + WebTerminal
 */

#include <Arduino.h>
#include "src/config.h"
#include "src/AppSettings.h"
#include "src/License.h"
#include "src/msp.h"
#include "src/Esp32CamBridge.h"
#include "src/WebTerminal.h"
#include "esp_system.h"
#include "src/SerialDebug.h"


bool appDebug = false;
HardwareSerial MSPSerial(1);
MSP msp;
Esp32CamBridge bridge;
WebTerminal web;
AppSettings settings;
License license(settings);

static bool droneArmed = false;
static bool webLockedOff = false;
static bool bridgeStarted = false;

void startBridge();

void onMspFrame(const MspFrame& f) {
  if (!f.valid) return;
  if (msp.isStatusFrame(f)) {
    const bool armed = msp.isArmed(f);
    if (armed != droneArmed) {
      droneArmed = armed;
      if (droneArmed) {
        Serial.println("[MSP] ARMED → WiFi SoftAP off (stays off)");
        web.stop();
        webLockedOff = true;
      } else Serial.println("[MSP] DISARMED (WiFi SoftAP remains off)");
    }
    return;
  }
  uint16_t rcVal = 0;
  if (msp.isRcFrame(f) && msp.rcChannel(f, rcVal)) {
    bridge.applyRcShutter(rcVal);
    return;
  }

  if (f.cmd == MSP2_GP_SET_SETTING) {
    if (f.size < 2) {
      msp.sendSetResult(0, 3, nullptr, 0);
      return;
    }
    const uint8_t id = f.payload[0], len = f.payload[1];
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
  if (f.cmd == MSP2_GP_GET_SETTINGS) {
    if (!bridge.isConnected()) {
      uint8_t z = 0;
      msp.sendV2(MSP2_GP_SETTINGS_REPORT, &z, 1);
      return;
    }
    bridge.querySettings();
    uint32_t t0 = millis();
    while (millis() - t0 < 1500) {
      delay(20);
      if (bridge.camera().getVideoResolution() != 0 || bridge.camera().getFramesPerSecond() != 0) break;
    }
    msp.sendSettingsReport(bridge.camera().getVideoResolution(), bridge.camera().getFramesPerSecond());
    Serial.printf("[MSP] GET_SETTINGS → Res=%u FPS=%u\n", bridge.camera().getVideoResolution(), bridge.camera().getFramesPerSecond());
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

void startBridge() {
  if (bridgeStarted) return;
  bridgeStarted = true;
  SerialDebug.setDebug(appDebug);
  if (!webLockedOff) web.begin();
  else Serial.println(F("Web SoftAP skipped (locked off after ARMED)"));
  bridge.begin();
  bridge.setDebug(appDebug);
  msp.begin(MSPSerial, MSP_RX_PIN, MSP_TX_PIN, MSP_BAUD);
  msp.setRcChannel(settings.getRcShutterChannel());
  msp.setDebug(appDebug);
  msp.setRawDump(appDebug);
  msp.onFrame(onMspFrame);
  delay(50);
  msp.sendV1(1);
  if (!bridge.connectAuto(5000)) Serial.println("!!! GoPro not connected – MSP active, BLE config via web");
  delay(150);
  bridge.registerStatusUpdates();
  delay(150);
  bridge.registerSettingUpdates();

  // Lightweight preset discovery: only uint32 preset IDs are retained.
  // Current preset ID is queried separately via legacy status 0x61.
  delay(150);
  bridge.queryAvailablePresets();
  delay(50);
  bridge.querySingleStatus(GoProProtocol::Status::CURRENT_PRESET_ID);

  Serial.printf("\nRC-Shutter: Kanal %u  HIGH>=%u  LOW<=%u\n", settings.getRcShutterChannel(), MSP_RC_HIGH_THRESHOLD, MSP_RC_LOW_THRESHOLD);
  Serial.println("\nSerial + Web: same commands (help)");
  Serial.println("Web terminal: same commands as serial");
  Serial.print("Web URL: http://");
  Serial.println(web.localIP());
}

void setup() {
  Serial.begin(115200);
  delay(300);
  settings.begin();
  web.configure(bridge, msp, settings, license, []() {
    startBridge();
  });
  Serial.println();
  Serial.println("========================================");
  Serial.printf("  %s  GoPro + MSP Bridge\n", GO_PRO_BRIDGE);
  Serial.println("========================================");
  Serial.print(F("Device ID: "));
  Serial.println(license.deviceId());
  license.check();
  if (license.isActive()) startBridge();
  else Serial.println(F("Waiting for LICENSE:<hash> (or factory whitelist)…"));
}

void loop() {
  msp.update();
  bridge.update();
  web.update();
  if (!license.isActive()) {
    delay(10);
    return;
  }
  static uint32_t lastRcPoll = 0;
  if (millis() - lastRcPoll >= MSP_RC_POLL_MS) {
    lastRcPoll = millis();
    msp.sendV1(105);
  }
  static uint32_t lastStatusPoll = 0;
  if (millis() - lastStatusPoll >= MSP_STATUS_POLL_MS) {
    lastStatusPoll = millis();
    msp.sendV1(101);
  }
  static uint32_t lastOsd = 0;
  if (millis() - lastOsd >= 1000) {
    lastOsd = millis();
    updateOsdFromCamera();
  }
}