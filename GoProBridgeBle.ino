/**
 * GoProBridgeBle.ino – Haupt-Sketch
 * ESP32: GoPro BLE + FC MSP (Betaflight peer OR KISS passthrough) + WebTerminal
 *
 * FC link mode is a runtime soft-switch (NVS + terminal "fc").
 */

#include <Arduino.h>
#include "config.h"
#include "src/AppSettings.h"
#include "src/License.h"
#include "src/msp.h"
#include "src/Esp32CamBridge.h"
#include "src/WebTerminal.h"
#include "src/MspPassthrough.h"
#include "esp_system.h"
#include "src/SerialDebug.h"

bool appDebug = false;

// Always available; AuSerial only begun in KISS mode.
HardwareSerial FcSerial(1);
HardwareSerial AuSerial(0);

Esp32CamBridge bridge;
WebTerminal web;
AppSettings settings;
License license(settings);
MSP msp(settings, appDebug);
MspPassthrough passthrough;

static bool droneArmed = false;
static bool userPresetActive[MSP::USER_MODE_COUNT] = {};
static bool mspLinkStarted_ = false;

void startBridge();

// Meldet, ob der gespeicherte FC-Link-Modus den KISS-Passthrough verwendet.
static bool useKiss() {
  return settings.isKissPassthrough();
}

/** Shared: USER1 shutter, USER2–4 preset slots via terminal/NVS aux mapping. */
static void handleUserModesFromRc() {
  bridge.applyUserModeShutter(msp.isUserModeActive(0));

  for (uint8_t i = 1; i < MSP::USER_MODE_COUNT; i++) {
    const bool active = msp.isUserModeActive(i);
    if (active && !userPresetActive[i]) {
      // USER mode just became active; check if a preset slot is assigned.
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

// Verarbeitet MSP-Status, RC-Modi und GoPro-Kommandos aus empfangenen Frames.
void onMspFrame(const MspFrame& f) {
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
    // KISS passthrough: RC not fed through msp.update() — inject cache.
    if (useKiss())
      msp.applyRcFrame(f);
    handleUserModesFromRc();
    return;
  }

  // ---- GoPro CMS via MSP2 (Betaflight peer) ----

  if (f.cmd == MSP2_GP_SET_SETTING) {
    if (f.direction != '<' || f.size < 2)
      return;

    const uint8_t settingId = f.payload[0];
    const uint8_t value = f.payload[1];
    Serial.printf("[MSP] SET  settingId=0x%02X value=0x%02X\n", settingId, value);

    if (!bridge.isConnected()) {
      msp.sendSetResult(settingId, 2 /* not connected */, &value, 1);
      return;
    }

    uint8_t statusOut = 2;
    const bool ok = bridge.setSetting(settingId, f.payload + 1, 1, &statusOut, 3000);
    // statusOut: 0=ok, 1=error, 2=not connected, 3=bad args, 4=timeout
    msp.sendSetResult(settingId, ok ? 0 : statusOut, &value, 1);
    return;
  }

  if (f.cmd == MSP2_GP_GET_SETTINGS) {
    if (f.direction != '<' || f.size < 1)
      return;

    const uint8_t settingId = f.payload[0];
    Serial.printf("[MSP] GET  settingId=0x%02X\n", settingId);

    if (settingId == GoProProtocol::Setting::RESOLUTION) {
      const uint8_t v = bridge.camera().getVideoResolution();
      Serial.printf("  Resolution : %s  (id=%u)\n",
                    bridge.camera().videoResolutionLabel(), (unsigned)v);
      msp.sendSettingsReport(settingId, v);
    } else if (settingId == GoProProtocol::Setting::FPS) {
      const uint8_t v = bridge.camera().getFramesPerSecond();
      Serial.printf("  FPS        : %s  (id=%u)\n",
                    bridge.camera().framesPerSecondLabel(), (unsigned)v);
      msp.sendSettingsReport(settingId, v);
    } else {
      Serial.printf("[MSP] GET: unsupported settingId=0x%02X\n", settingId);
    }
    return;
  }

  if (f.cmd == MSP2_GP_GET_SETTING_CAPABILITIES) {
    if (f.direction != '<' || f.size < 1)
      return;

    const uint8_t settingId = f.payload[0];
    Serial.printf("[MSP] CAPS settingId=0x%02X\n", settingId);

    if (!bridge.isConnected()) {
      Serial.println("[MSP] CAPS: not connected");
      msp.sendSettingCapabilitiesReport(settingId, nullptr, 0);
      return;
    }

    // Fire BLE query (begin is inside querySettingCapabilities) and wait.
    if (!bridge.querySettingCapabilities(settingId)) {
      Serial.println("[MSP] CAPS: BLE TX failed");
      msp.sendSettingCapabilitiesReport(settingId, nullptr, 0);
      return;
    }

    if (!bridge.camera().queryWait().wait(3000)) {
      Serial.println("[MSP] CAPS: BLE timeout / error");
      msp.sendSettingCapabilitiesReport(settingId, nullptr, 0);
      return;
    }

    uint8_t count = 0;
    const uint8_t* values = bridge.camera().getSettingCapabilities(settingId, count);
    Serial.printf("[MSP] CAPS: settingId=%u count=%u values:", settingId, count);
    for (uint8_t i = 0; i < count; ++i)
      Serial.printf(" 0x%02X", values[i]);
    Serial.println();

    msp.sendSettingCapabilitiesReport(settingId, values, count);
    return;
  }
}

// Sendet Kamera-OSD-Zeilen oder einen Offline-Hinweis über DisplayPort.
void injectOsd() {
  char l0[32], l1[32], l2[32], l3[32];
  if (!bridge.isConnected()) {
    snprintf(l0, sizeof(l0), "OFFLINE");
    snprintf(l1, sizeof(l1), "--");
    snprintf(l2, sizeof(l2), "--");
    snprintf(l3, sizeof(l3), "--");
    passthrough.injectDisplayPortOsd(l0, l1, l2, l3, 0);
  } else {
    bridge.camera().getCustomOsdMsg1(l0, sizeof(l0));
    bridge.camera().getCustomOsdMsg2(l1, sizeof(l1));
    bridge.camera().getCustomOsdMsg3(l2, sizeof(l2));
    bridge.camera().getCustomOsdMsg4(l3, sizeof(l3));
    passthrough.injectDisplayPortOsd(l0, l1, l2, l3, 0);
  }
}

// Aktualisiert die vier benutzerdefinierten OSD-Zeilen des Betaflight-Peers.
void updateOsdFromCamera() {
  char l0[32], l1[32], l2[32], l3[32];
  if (!bridge.isConnected()) {
    snprintf(l0, sizeof(l0), "OFFLINE");
    msp.sendCustomOsd(0, l0);
  } else {
    bridge.camera().getCustomOsdMsg1(l0, sizeof(l0));
    bridge.camera().getCustomOsdMsg2(l1, sizeof(l1));
    bridge.camera().getCustomOsdMsg3(l2, sizeof(l2));
    bridge.camera().getCustomOsdMsg4(l3, sizeof(l3));
    msp.sendCustomOsd(0, l0);
    msp.sendCustomOsd(1, l1);
    msp.sendCustomOsd(2, l2);
    msp.sendCustomOsd(3, l3);
  }
}

// Startet Web-Terminal, ausgewählten MSP-Link und die GoPro-BLE-Verbindung.
void startBridge() {
  SerialDebug.setDebug(appDebug);
  web.begin();

  if (useKiss()) {
    Serial.println("[LINK] KISS passthrough (FC ↔ Air Unit + DisplayPort OSD)");
    passthrough.begin(FcSerial, MSP_RX_PIN, MSP_TX_PIN, AuSerial, AIR_UNIT_RX_PIN, AIR_UNIT_TX_PIN, MSP_BAUD);
    msp.begin(AuSerial, AIR_UNIT_RX_PIN, AIR_UNIT_TX_PIN, MSP_BAUD);
    passthrough.setAirUnitMsp(&msp);
    passthrough.onFcFrame(onMspFrame);
  } else {
    Serial.println("[LINK] Betaflight MSP peer");
    msp.begin(FcSerial, MSP_RX_PIN, MSP_TX_PIN, MSP_BAUD);
    msp.onFrame(onMspFrame);
  }

  mspLinkStarted_ = true;

  delay(50);
  bridge.begin();
  delay(50);
  if (!bridge.connectAuto(5000))
    Serial.println("!!! GoPro not connected – MSP active, BLE config via web");
}

// Initialisiert Serial, NVS, Lizenz und die Haupt-Bridge beim Gerätestart.
void setup() {
  Serial.begin(115200);
  delay(300);
  settings.begin();
  web.configure(bridge, msp, settings, license);
  Serial.println();
  Serial.println("========================================");
  Serial.printf("  %s  GoPro + MSP Bridge\n", GO_PRO_BRIDGE);
  Serial.println("========================================");
  Serial.print(F("Device ID: "));
  Serial.println(license.deviceId());
  license.check();
  if (license.isActive())
    startBridge();
  else
    Serial.println(F("Waiting for LICENSE:<hash> (or factory whitelist)…"));
}

// Bedient MSP/BLE/WebSocket und taktet RC-, Status- und OSD-Abfragen.
void loop() {

  static uint32_t lastOsd = 0;
  static uint32_t lastStatusPoll = 0;
  static uint32_t lastRcPoll = 0;

  if (mspLinkStarted_) {
    if (useKiss())
      passthrough.update();
    else
      msp.update();
  }
  bridge.update();
  web.update();

  if (!license.isActive()) {
    delay(10);
    return;
  }

  if (!mspLinkStarted_)
    return;

  if (useKiss()) {

    if (millis() - lastRcPoll >= MSP_RC_POLL_MS) {
      lastRcPoll = millis();
      passthrough.requestFcV1(MSP_RC);
    }

    if (millis() - lastStatusPoll >= MSP_STATUS_POLL_MS) {
      lastStatusPoll = millis();
      passthrough.requestFcV1(MSP_STATUS);
    }
    if (millis() - lastOsd >= MSP_OSD_INTERVAL_MS) {
      lastOsd = millis();
      injectOsd();
    }

  } else {

    if (millis() - lastRcPoll >= MSP_RC_POLL_MS) {
      lastRcPoll = millis();
      msp.requestV1(MSP_RC);
      msp.requestModeRanges();
    }
    if (millis() - lastStatusPoll >= MSP_STATUS_POLL_MS) {
      lastStatusPoll = millis();
      msp.requestV1(MSP_STATUS);
    }

    if (millis() - lastOsd >= MSP_OSD_INTERVAL_MS) {
      lastOsd = millis();
      updateOsdFromCamera();
    }
  }
}
