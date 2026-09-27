/**
 * GoProBridgeBle.ino – Haupt-Sketch
 * ESP32: GoPro BLE + FC MSP (Betaflight peer OR KISS passthrough) + WebTerminal
 */

#include <Arduino.h>
#include "src/config.h"
#include "src/AppSettings.h"
#include "src/License.h"
#include "src/msp.h"
#include "src/Esp32CamBridge.h"
#include "src/WebTerminal.h"
#include "src/MspPassthrough.h"
#include "esp_system.h"
#include "src/SerialDebug.h"

bool appDebug = false;

HardwareSerial FcSerial(1);
#if FC_LINK_MODE == FC_LINK_MODE_KISS_PASSTHROUGH
HardwareSerial AuSerial(0);
#endif

Esp32CamBridge bridge;
WebTerminal web;
AppSettings settings;
License license(settings);
MSP msp(settings, appDebug);

#if FC_LINK_MODE == FC_LINK_MODE_KISS_PASSTHROUGH
MspPassthrough passthrough;
#endif

static bool droneArmed = false;
static bool userPresetActive[MSP::USER_MODE_COUNT] = {};

void startBridge();

/** Shared: USER1 shutter, USER2–4 preset slots via terminal/NVS aux mapping. */
static void handleUserModesFromRc()
{
  // USER1 → recording (same mapping as BF: aux ranges from terminal or MODE_RANGES)
  bridge.applyUserModeShutter(msp.isUserModeActive(0));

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
        bridge.loadPreset(slot);
      }
    }
    userPresetActive[i] = active;
  }
}

void onMspFrame(const MspFrame& f)
{
  if (!f.valid)
    return;

  if (f.cmd == MSP_STATUS && f.size >= 7) {
    const bool armed = msp.isArmed(f);
    if (armed != droneArmed) {
      droneArmed = armed;
      if (droneArmed) {
        Serial.println("[MSP] ARMED → WiFi SoftAP off (stays off)");
        web.stop();
      }
    }
    return;
  }

  if (f.cmd == MSP_RC) {
    // Passthrough path: RC was not fed through msp.update() — inject cache.
    msp.applyRcFrame(f);
    handleUserModesFromRc();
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

void updateOsdFromCamera()
{
  char l0[32], l1[32], l2[32], l3[32];
  if (!bridge.isConnected()) {
    snprintf(l0, sizeof(l0), "OFFLINE");
    snprintf(l1, sizeof(l1), "--");
    snprintf(l2, sizeof(l2), "--");
    snprintf(l3, sizeof(l3), "--");
  } else {
    bridge.camera().getCustomOsdMsg1(l0, sizeof(l0));
    bridge.camera().getCustomOsdMsg2(l1, sizeof(l1));
    bridge.camera().getCustomOsdMsg3(l2, sizeof(l2));
    bridge.camera().getCustomOsdMsg4(l3, sizeof(l3));
  }

#if FC_LINK_MODE == FC_LINK_MODE_KISS_PASSTHROUGH
  passthrough.injectDisplayPortOsd(l0, l1, l2, l3, 0);
#else
  msp.sendCustomOsd(0, l0);
  msp.sendCustomOsd(1, l1);
  msp.sendCustomOsd(2, l2);
  msp.sendCustomOsd(3, l3);
#endif
}

void startBridge()
{
  SerialDebug.setDebug(appDebug);
  web.begin();

#if FC_LINK_MODE == FC_LINK_MODE_KISS_PASSTHROUGH
  Serial.println("[LINK] KISS passthrough (FC ↔ Air Unit + DisplayPort OSD)");
  Serial.println("[LINK] USER mapping: set via terminal  aux <user> <aux> <min> <max>");
  passthrough.begin(FcSerial, KISS_RX_PIN, KISS_TX_PIN,
                    AuSerial, AIR_UNIT_RX_PIN, AIR_UNIT_TX_PIN, MSP_BAUD);
  msp.begin(AuSerial, AIR_UNIT_RX_PIN, AIR_UNIT_TX_PIN, MSP_BAUD);
  passthrough.setAirUnitMsp(&msp);
  passthrough.onFcFrame(onMspFrame);
#else
  Serial.println("[LINK] Betaflight MSP peer");
  msp.begin(FcSerial, MSP_RX_PIN, MSP_TX_PIN, MSP_BAUD);
  msp.onFrame(onMspFrame);
  delay(50);
  msp.requestV1(1);
  delay(50);
  msp.requestModeRanges();
#endif

  delay(50);
  bridge.begin();
  delay(50);
  if (!bridge.connectAuto(5000))
    Serial.println("!!! GoPro not connected – MSP active, BLE config via web");
}

void setup()
{
  Serial.begin(115200);
  delay(300);
  settings.begin();
  web.configure(bridge, msp, settings, license);
  Serial.println();
  Serial.println("========================================");
  Serial.printf("  %s  GoPro + MSP Bridge\n", GO_PRO_BRIDGE);
#if FC_LINK_MODE == FC_LINK_MODE_KISS_PASSTHROUGH
  Serial.println("  FC mode: KISS passthrough");
#else
  Serial.println("  FC mode: Betaflight");
#endif
  Serial.println("========================================");
  Serial.print(F("Device ID: "));
  Serial.println(license.deviceId());
  license.check();
  if (license.isActive())
    startBridge();
  else
    Serial.println(F("Waiting for LICENSE:<hash> (or factory whitelist)…"));
}

void loop()
{
#if FC_LINK_MODE == FC_LINK_MODE_KISS_PASSTHROUGH
  passthrough.update();
#else
  msp.update();
#endif
  bridge.update();
  web.update();

  if (!license.isActive()) {
    delay(10);
    return;
  }

#if FC_LINK_MODE == FC_LINK_MODE_KISS_PASSTHROUGH
  static uint32_t lastRcPoll = 0;
  if (millis() - lastRcPoll >= MSP_RC_POLL_MS) {
    lastRcPoll = millis();
    passthrough.requestFcV1(MSP_RC);
  }
  static uint32_t lastStatusPoll = 0;
  if (millis() - lastStatusPoll >= MSP_STATUS_POLL_MS) {
    lastStatusPoll = millis();
    passthrough.requestFcV1(MSP_STATUS);
  }
#else
  static uint32_t lastRcPoll = 0;
  if (millis() - lastRcPoll >= MSP_RC_POLL_MS) {
    lastRcPoll = millis();
    msp.requestV1(MSP_RC);
    // MODE_RANGES only until first answer (flag inside requestModeRanges)
    msp.requestModeRanges();
  }
  static uint32_t lastStatusPoll = 0;
  if (millis() - lastStatusPoll >= MSP_STATUS_POLL_MS) {
    lastStatusPoll = millis();
    msp.requestV1(MSP_STATUS);
  }
#endif

  static uint32_t lastOsd = 0;
  if (millis() - lastOsd >= MSP_OSD_INTERVAL_MS) {
    lastOsd = millis();
    updateOsdFromCamera();
  }
}
