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
static bool userPresetActive[MSP::USER_MODE_COUNT] = {};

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
    // USER1 controls recording only. The bridge owns the shutter edge logic.
    bridge.applyUserModeShutter(msp.isUserModeActive(0));

    // USER2..USER4 → bound preset slot (NVS), rising edge only.
    for (uint8_t i = 1; i < MSP::USER_MODE_COUNT; i++) {
      const bool active = msp.isUserModeActive(i);
      if (active && !userPresetActive[i]) {
        const uint8_t slot = settings.getUserPresetSlot(i);
        if (slot == AppSettings::PRESET_SLOT_DISABLED) {
          Serial.printf("[MSP] USER%u → preset binding disabled\n", i + 1);
        } else if (slot >= bridge.camera().getPresetCount()) {
          Serial.printf("[MSP] USER%u → slot %u out of range (have %u)\n",
                        i + 1, slot, bridge.camera().getPresetCount());
        } else {
          Serial.printf("[MSP] USER%u → preset slot %u (id=%lu)\n",
                        i + 1, slot,
                        static_cast<unsigned long>(bridge.camera().getPresetId(slot)));
          bridge.loadPreset(slot);
        }
      }
      userPresetActive[i] = active;
    }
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
  msp.requestV1(1);
  delay(50);
  msp.requestModeRanges();

  if (!bridge.connectAuto(5000)) Serial.println("!!! GoPro not connected – MSP active, BLE config via web");
  delay(150);
  bridge.registerStatusUpdates();
  delay(150);
  bridge.registerSettingUpdates();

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
    msp.requestV1(105);
  }
  static uint32_t lastStatusPoll = 0;
  if (millis() - lastStatusPoll >= MSP_STATUS_POLL_MS) {
    lastStatusPoll = millis();
    msp.requestV1(101);
    msp.requestModeRanges();
  }
  static uint32_t lastOsd = 0;
  if (millis() - lastOsd >= 1000) {
    lastOsd = millis();
    updateOsdFromCamera();
  }
}
