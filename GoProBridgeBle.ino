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

Esp32CamBridge bridge;
WebTerminal web;
AppSettings settings;
License license(settings);
MSP msp(settings, appDebug);

static bool droneArmed = false;
static bool webLockedOff = false;
static bool bridgeStarted = false;
static bool userRecording = false;
static bool userModeState[MSP::USER_MODE_COUNT] = {};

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

  if (msp.isRcFrame(f)) {
    // USER1 controls recording only.
    const bool user1Active = msp.isUserModeActive(0);
    if (user1Active != userRecording) {
      userRecording = user1Active;
      Serial.printf("[MSP] USER1 recording: %s\n",
                    userRecording ? "START" : "STOP");
      bridge.applyRcShutter(userRecording ? MSP_RC_HIGH_THRESHOLD : MSP_RC_LOW_THRESHOLD);
    }

    // USER2..USER4 activate GoPro presets 1..3 on the rising edge.
    for (uint8_t i = 1; i < MSP::USER_MODE_COUNT; i++) {
      const bool active = msp.isUserModeActive(i);
      if (active && !userModeState[i]) {
        const uint8_t presetIndex = i - 1;
        Serial.printf("[MSP] USER%u → Preset %u\n", i + 1, presetIndex + 1);
        bridge.loadPreset(presetIndex);
      }
      userModeState[i] = active;
    }

    userModeState[0] = user1Active;
    return;
  }

  if (f.cmd == MSP2_GP_SET_SETTING) {
    Serial.printf("[MSP] SET  cmd=0x%02X\n", f.cmd);
    return;
  }
  if (f.cmd == MSP2_GP_GET_SETTINGS) {
    Serial.printf("[MSP] GET  cmd=0x%02X\n", f.cmd);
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

  //  msp.begin(MSPSerial, MSP_KISS_RX_PIN, MSP_KISS_TX_PIN, MSP_BAUD);
  msp.begin(MSPSerial, MSP_RX_PIN, MSP_TX_PIN, MSP_BAUD);
  msp.onFrame(onMspFrame);
  delay(50);
  msp.sendV1(1);
  delay(50);
  msp.requestModeRanges();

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
    msp.requestModeRanges();
  }
  static uint32_t lastOsd = 0;
  if (millis() - lastOsd >= 1000) {
    lastOsd = millis();
    updateOsdFromCamera();
  }
}