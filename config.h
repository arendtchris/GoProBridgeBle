#pragma once

/**
 * config.h – Zentrale Projekt-Konfiguration
 *
 * Board-Pins (C3/C6/S3), WiFi SoftAP, MSP-UART und RC→Shutter-Schwellen.
 * FC-Link-Modus (Betaflight / KISS) ist Runtime-Softswitch in NVS, nicht hier.
 */

// ---------------------------------------------------------------------------
// FC link mode values (stored in NVS key "fc_link", default = BETAFLIGHT)
// ---------------------------------------------------------------------------
#define FC_LINK_BETAFLIGHT         1   // MSP peer, Custom OSD
#define FC_LINK_KISS_PASSTHROUGH   0   // FC ↔ Air Unit + DisplayPort inject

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
// MSP RC poll / OSD
// USER1–4: terminal "aux" / NVS (BF also MODE_RANGES).
// ---------------------------------------------------------------------------
#define MSP_RC_HIGH_THRESHOLD   1700
#define MSP_RC_LOW_THRESHOLD    1300
#define MSP_RC_POLL_MS          100
#define MSP_STATUS_POLL_MS      200
#define MSP_OSD_INTERVAL_MS     1000

// ---------------------------------------------------------------------------
// Board-abhängige Pins
// ---------------------------------------------------------------------------
#if CONFIG_IDF_TARGET_ESP32S3

#define GO_PRO_BRIDGE "ESP32-S3"
#define MSP_RX_PIN 17
#define MSP_TX_PIN 16
#define AIR_UNIT_RX_PIN 4
#define AIR_UNIT_TX_PIN 5
#define GO_PRO_LED_PIN 8

#elif CONFIG_IDF_TARGET_ESP32C3

#define GO_PRO_BRIDGE "ESP32-C3"
#define MSP_RX_PIN 4
#define MSP_TX_PIN 3
#define AIR_UNIT_RX_PIN 2
#define AIR_UNIT_TX_PIN 1
#define GO_PRO_LED_PIN 8

#elif CONFIG_IDF_TARGET_ESP32C6

#define GO_PRO_BRIDGE "ESP32-C6"
#define MSP_RX_PIN 17
#define MSP_TX_PIN 16
#define AIR_UNIT_RX_PIN 4
#define AIR_UNIT_TX_PIN 5
#define GO_PRO_LED_PIN 8

#else
#error "Unsupported ESP32 target (nur S3 / C3 / C6)"
#endif
