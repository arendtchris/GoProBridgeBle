#pragma once

// ===================== Konfiguration =====================

#define MSP_BAUD            115200

// BLE-Debug aktivieren: Notify-HEX-Dump und Keep-Alive-Log einschalten
// #define BLE_DEBUG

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
