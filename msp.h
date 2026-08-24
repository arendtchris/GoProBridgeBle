#pragma once
#include <Arduino.h>
#include <HardwareSerial.h>
#include "config.h"

// ===================== Konfiguration =====================

// MSP DisplayPort
#define MSP_DISPLAYPORT          182

// Sub-commands
#define MSP_DP_HEARTBEAT         0
#define MSP_DP_RELEASE           1
#define MSP_DP_CLEAR_SCREEN      2
#define MSP_DP_WRITE_STRING      3
#define MSP_DP_DRAW_SCREEN       4
#define MSP_DP_OPTIONS           5
#define MSP_DP_SYS               6

#define MSP2_SET_TEXT       0x3007
#define MSP2TEXT_CUSTOM_MSG_0  7
#define CUSTOM_MSG_MAX_NUM  8

// ===================== Frame-Struktur =====================
struct MspFrame {
  bool     isV2;
  char     direction;       // '<' = Request, '>' = Reply
  uint16_t cmd;
  uint16_t size;
  uint8_t  payload[256];
  uint8_t  checksum;
  bool     valid;
};

// ===================== Parser-Klasse =====================
class MspParser {
public:
  MspParser();
  void reset();
  bool feed(uint8_t b, MspFrame& out);

private:
  enum State {
    IDLE, HEADER_START, HEADER_M, HEADER_DIR,
    HEADER_SIZE, HEADER_SIZE_H, HEADER_CMD, HEADER_CMD_H,
    PAYLOAD, CHECKSUM
  };

  State    state;
  uint16_t idx;
  MspFrame frame;
  uint8_t  checksum;
  uint32_t lastByteMs;  // Timestamp des letzten empfangenen Bytes (für Assembler-Timeout)

  static uint8_t crc8_dvb_s2(uint8_t crc, uint8_t a);
};

// ===================== MSP-Klasse (Haupt-Interface) =====================
class MSP {
public:
  MSP();

  // Initialisierung (nur einmal aufrufen!)
  void begin(HardwareSerial& serial, int8_t rxPin, int8_t txPin, uint32_t baud = MSP_BAUD);

  // Non-blocking Update – muss regelmäßig in loop() aufgerufen werden
  void update();

  // Senden
  void sendV1(uint8_t cmd, const uint8_t* payload = nullptr, uint8_t size = 0);
  void sendV2(uint16_t cmd, const uint8_t* payload = nullptr, uint16_t size = 0);

  // Custom OSD
  void sendCustomOsd(uint8_t index, const char* text);
  void sendCustomOsdAll(const char* texts[CUSTOM_MSG_MAX_NUM]);

  // Debug
  void setDebug(bool enable)          { debugEnabled = enable; }
  void setRawDump(bool enable)        { rawDumpEnabled = enable; }
  void setForwardRaw(bool enable)     { forwardRaw = enable; }   // Roh-Bytes an Serial weiterleiten

  bool isDebug() const { return debugEnabled; }
  bool isRawDump() const { return rawDumpEnabled; }

  // Letzter gültiger Frame (nur lesen)
  const MspFrame& lastFrame() const { return last; }

  // Callback für fertige Frames (optional)
  using FrameCallback = void (*)(const MspFrame&);
  void onFrame(FrameCallback cb) { frameCb = cb; }

private:
  HardwareSerial* port;
  MspParser       parser;
  MspFrame        last;
 
  // ... bestehend ...
  bool debugEnabled   = false;
  bool rawDumpEnabled = false;    // Hex-Dump des Incoming-Streams
  bool forwardRaw     = false;    // zusätzlich an USB-Serial spiegeln

  FrameCallback   frameCb;

  void debugRaw(uint8_t b);
  void printFrame(const MspFrame& f);
  static uint8_t crc8(uint8_t crc, uint8_t a);
};