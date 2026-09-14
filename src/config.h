#pragma once

/**
 * config.h – Zentrale Projekt-Konfiguration
 *
 * Board-Pins (C3/C6/S3), WiFi SoftAP, MSP-UART und RC→Shutter-Schwellen.
 * Wird von Camera, MSP und WebTerminal eingebunden.
 */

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
// MSP RC → GoPro Shutter
// Kanal-Index 0-basiert: 0=Roll … 3=Throttle, 4=AUX1, 5=AUX2, …
// ---------------------------------------------------------------------------
#define MSP_RC_SHUTTER_CH       4       // Default 0-basiert: 4 = AUX1 (BF CH5)
// Laufzeit änderbar: Web/Serial "aux" / "aux 5"  (NVS)
#define MSP_RC_HIGH_THRESHOLD   1700    // darüber = Aufnahme AN
#define MSP_RC_LOW_THRESHOLD    1300    // darunter = Aufnahme AUS
#define MSP_RC_POLL_MS          100     // MSP_RC abfragen
#define MSP_STATUS_POLL_MS      200     // MSP_STATUS (Armed) abfragen
// Bei Armed: SoftAP aus (weniger Funk-Interferenz)

// ---------------------------------------------------------------------------
// Board-abhängige Pins
// ---------------------------------------------------------------------------
#if CONFIG_IDF_TARGET_ESP32S3

#define GO_PRO_BRIDGE "ESP32-S3"
#define MSP_RX_PIN 18
#define MSP_TX_PIN 17
#define GO_PRO_LED_PIN 48




#elif CONFIG_IDF_TARGET_ESP32C3

#define GO_PRO_BRIDGE "ESP32-C3"
#define MSP_RX_PIN 20
#define MSP_TX_PIN 21
#define GO_PRO_LED_PIN 8

#define MSP_KISS_RX_PIN 4
#define MSP_KISS_TX_PIN 3

#elif CONFIG_IDF_TARGET_ESP32C6

#define GO_PRO_BRIDGE "ESP32-C6"
#define MSP_RX_PIN 17
#define MSP_TX_PIN 16
#define GO_PRO_LED_PIN 8

#else
#error "Unsupported ESP32 target (nur S3 / C3 / C6)"
#endif
