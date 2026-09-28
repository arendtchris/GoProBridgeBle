#pragma once

/**
 * config.h – Zentrale Projekt-Konfiguration
 *
 * Board-Pins (C3/C6/S3), WiFi SoftAP, MSP-UART und RC→Shutter-Schwellen.
 * Wird von Camera, MSP und WebTerminal eingebunden.
 */

// ---------------------------------------------------------------------------
// FC link mode
//   0 = Betaflight side-UART (MSP peer, Custom OSD, USER modes)
//   1 = KISS passthrough (FC ↔ Air Unit + DisplayPort inject)
// ---------------------------------------------------------------------------

#define FC_LINK_MODE_KISS_PASSTHROUGH  1

// ---------------------------------------------------------------------------
// MSP UART
// ---------------------------------------------------------------------------
#define MSP_BAUD                115200

// ---------------------------------------------------------------------------
// WiFi SoftAP (Web-Terminal, nur BLE-Config)
// ---------------------------------------------------------------------------
#define WIFI_AP_SSID            "GoProBridge"
#define WIFI_AP_PASS            "gopro1234"   // mind. 8 Zeichen
#define WIFI_AP_CHANNEL         1

// ---------------------------------------------------------------------------
// MSP RC → GoPro Shutter / presets (KISS: raw AUX, no MODE_RANGES)
// Kanal-Index 0-basiert: 0=Roll … 3=Throttle, 4=AUX1, 5=AUX2, …
// ---------------------------------------------------------------------------
// USER1–4 channel ranges: terminal "aux" / NVS overrides (BF also MODE_RANGES).
// Example: aux 1 1 1700 2100   → USER1 on AUX1 high
#define MSP_RC_HIGH_THRESHOLD   1700
#define MSP_RC_LOW_THRESHOLD    1300
#define MSP_RC_POLL_MS          100
#define MSP_STATUS_POLL_MS      200
#define MSP_OSD_INTERVAL_MS      1000

// ---------------------------------------------------------------------------
// Board-abhängige Pins
// ---------------------------------------------------------------------------
#if CONFIG_IDF_TARGET_ESP32S3

#define GO_PRO_BRIDGE "ESP32-S3"
// FC UART copy from c6 change if needet
#define MSP_RX_PIN 17
#define MSP_TX_PIN 16

// DJI Air Unit UART
#define AIR_UNIT_RX_PIN 4
#define AIR_UNIT_TX_PIN 5

// LED Pin
#define GO_PRO_LED_PIN 8

#elif CONFIG_IDF_TARGET_ESP32C3

#define GO_PRO_BRIDGE "ESP32-C3"
// FC UART
#define MSP_RX_PIN 4
#define MSP_TX_PIN 3

// DJI Air Unit UART
#define AIR_UNIT_RX_PIN 2
#define AIR_UNIT_TX_PIN 1

// LED Pin
#define GO_PRO_LED_PIN 8

#elif CONFIG_IDF_TARGET_ESP32C6

#define GO_PRO_BRIDGE "ESP32-C6"
// FC UART
#define MSP_RX_PIN 17
#define MSP_TX_PIN 16

// DJI Air Unit UART
#define AIR_UNIT_RX_PIN 4
#define AIR_UNIT_TX_PIN 5

// LED Pin
#define GO_PRO_LED_PIN 8

#else
#error "Unsupported ESP32 target (nur S3 / C3 / C6)"
#endif
