//#pragma once

// ===================== Konfiguration =====================

#define MSP_BAUD            115200

// ---------- WiFi SoftAP (Web-Terminal) ----------
#define WIFI_AP_SSID        "GoProBridge"
#define WIFI_AP_PASS        "gopro1234"   // mind. 8 Zeichen
#define WIFI_AP_CHANNEL     1

// ---------- MSP RC → GoPro Shutter ----------
// Kanal-Index (0-basiert): 0=Roll … 3=Throttle, 4=AUX1, 5=AUX2, …
#define MSP_RC_SHUTTER_CH       4       // AUX1
#define MSP_RC_HIGH_THRESHOLD   1700    // darüber = Aufnahme AN
#define MSP_RC_LOW_THRESHOLD    1300    // darunter = Aufnahme AUS
#define MSP_RC_POLL_MS          100     // wie oft MSP_RC abfragen
#define MSP_STATUS_POLL_MS      200     // MSP_STATUS → Armed-Erkennung
// Bei Armed: WiFi SoftAP aus (weniger Interferenzen)

#if CONFIG_IDF_TARGET_ESP32S3

#define GO_PRO_BRIDGE "ESP32-S3"
#define MSP_RX_PIN 18
#define MSP_TX_PIN 17

#elif CONFIG_IDF_TARGET_ESP32C3

#define GO_PRO_BRIDGE "ESP32-C3"
#define MSP_RX_PIN 20
#define MSP_TX_PIN 21

#elif CONFIG_IDF_TARGET_ESP32C6

#define GO_PRO_BRIDGE "ESP32-C6"
#define MSP_RX_PIN 17
#define MSP_TX_PIN 16

#else

#error "Unsupported ESP32 target"

#endif
