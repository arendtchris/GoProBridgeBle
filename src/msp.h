#pragma once

#include <Arduino.h>
#include <HardwareSerial.h>
#include "config.h"

/**
 * msp.h – Betaflight/iNav MSP v1 + v2
 *
 * MspParser: non-blocking Byte-Parser
 * MSP: UART-IO, Custom-OSD (MSP2_SET_TEXT: type, len, text), Frame-Callback
 */

// ---------------------------------------------------------------------------
// MSP DisplayPort / Custom Text
// ---------------------------------------------------------------------------
#define MSP_DISPLAYPORT            182

#define MSP_DP_HEARTBEAT           0
#define MSP_DP_RELEASE             1
#define MSP_DP_CLEAR_SCREEN        2
#define MSP_DP_WRITE_STRING        3
#define MSP_DP_DRAW_SCREEN         4
#define MSP_DP_OPTIONS             5
#define MSP_DP_SYS                 6

#define MSP2_SET_TEXT              0x3007

// GoPro Bridge ↔ FC (Custom, Request/Answer)
#define MSP2_GP_SET_SETTING         0x4001  // FC→ESP: generisches Setting setzen
#define MSP2_GP_SET_RESULT          0x4002  // ESP→FC: Ergebnis
#define MSP2_GP_GET_SETTINGS        0x4003  // FC→ESP: Settings anfordern
#define MSP2_GP_SETTINGS_REPORT     0x4004  // ESP→FC: Setting-Werte
#define MSP2TEXT_CUSTOM_MSG_0      7
#define CUSTOM_MSG_MAX_NUM         4   // Betaflight OSD_CUSTOM_MSG_COUNT

// ---------------------------------------------------------------------------
// Frame
// ---------------------------------------------------------------------------
struct MspFrame {
  bool     isV2;
  char     direction;   // '<' Request, '>' Reply
  uint16_t cmd;
  uint16_t size;
  uint8_t  payload[256];
  uint8_t  checksum;
  bool     valid;
};

// ---------------------------------------------------------------------------
// MspParser – State-Machine für eingehende Bytes
// ---------------------------------------------------------------------------
class MspParser {
public:
  MspParser();
  void reset();
  /** Ein Byte füttern; true = vollständiger gültiger Frame in out. */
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

  static uint8_t crc8_dvb_s2(uint8_t crc, uint8_t a);
};

// ---------------------------------------------------------------------------
// MSP – Haupt-Interface
// ---------------------------------------------------------------------------
class MSP {
public:
  MSP(bool debug = false);

  // ---- Lifecycle ----
  void begin(HardwareSerial& serial, int8_t rxPin, int8_t txPin,
             uint32_t baud = MSP_BAUD);
  void update();  // non-blocking, in loop()

  // ---- Senden ----
  void sendV1(uint8_t cmd, const uint8_t* payload = nullptr, uint8_t size = 0);
  void sendV2(uint16_t cmd, const uint8_t* payload = nullptr, uint16_t size = 0);

  // ---- Custom OSD (MSP2_SET_TEXT) ----
  void sendCustomOsd(uint8_t index, const char* text);
  void sendCustomOsdAll(const char* texts[CUSTOM_MSG_MAX_NUM]);

  // ---- GoPro Settings Bridge (0x4002 / 0x4004) ----
  void sendSetResult(uint8_t settingId, uint8_t status,
                     const uint8_t* value = nullptr, uint8_t valueLen = 0);
  /** REPORT: Resolution (id 0x02) + FPS (id 0x03). */
  void sendSettingsReport(uint8_t resolution, uint8_t fps);

  // ---- Frame-Auswertung (STATUS / RC / MODE RANGES) ----
  static constexpr uint16_t CMD_STATUS     = 101;  // MSP_STATUS
  static constexpr uint16_t CMD_RC         = 105;  // MSP_RC
  static constexpr uint16_t CMD_MODE_RANGES = 34;  // MSP_MODE_RANGES

  // Betaflight USER1..USER4 mode IDs.
  static constexpr uint8_t MODE_USER1 = 0x28;
  static constexpr uint8_t MODE_USER2 = 0x29;
  static constexpr uint8_t MODE_USER3 = 0x2A;
  static constexpr uint8_t MODE_USER4 = 0x2B;
  static constexpr uint8_t USER_MODE_COUNT = 4;
  static constexpr uint8_t MAX_RC_CHANNELS = 16;

  struct ModeRange {
    uint8_t auxChannel = 0;  // 0 = AUX1, 1 = AUX2, ...
    uint8_t startStep  = 0;
    uint8_t endStep    = 0;
    bool    valid      = false;
  };

  /** true wenn Frame MSP_STATUS mit genügend Payload ist. */
  bool isStatusFrame(const MspFrame& f) const;

  /**
   * Armed-Flag (Bit0) aus MSP_STATUS.
   * @return true = armed; false = disarmed oder kein gültiger STATUS-Frame
   */
  bool isArmed(const MspFrame& f) const;

  /** true wenn Frame MSP_RC ist. */
  bool isRcFrame(const MspFrame& f) const;

  /**
   * Request the current Betaflight mode ranges (MSP_MODE_RANGES).
   * The response is parsed automatically by update().
   */
  void requestModeRanges();

  /**
   * USER1..USER4 configuration as received from MSP_MODE_RANGES.
   * userIndex: 0=USER1, 1=USER2, 2=USER3, 3=USER4.
   */
  const ModeRange& userModeRange(uint8_t userIndex) const;

  /**
   * True when the cached RC data currently puts the selected USER mode
   * inside its configured AUX range.
   */
  bool isUserModeActive(uint8_t userIndex) const;

  /** Last cached RC value for an AUX channel (0-based AUX index). */
  bool auxChannel(uint8_t auxIndex, uint16_t& value) const;

  /** RC-Kanal für Shutter (0-basiert), Default aus config / setRcChannel. */
  void setRcChannel(uint8_t channel);
  uint8_t getRcChannel() const { return rcChannelIndex_; }

  /**
   * Wert des konfigurierten RC-Kanals (setRcChannel).
   * @return true und value gesetzt, wenn Frame RC und Kanal gültig
   */
  bool rcChannel(const MspFrame& f, uint16_t& value) const;

  // ---- Letzter Frame / Callback ----
  const MspFrame& lastFrame() const { return last; }

  using FrameCallback = void (*)(const MspFrame&);
  void onFrame(FrameCallback cb) { frameCb = cb; }

private:
  HardwareSerial* port = nullptr;
  MspParser       parser;
  MspFrame        last;

  bool debugEnabled   = false;
  bool rawDumpEnabled = false;
  bool forwardRaw     = false;

  FrameCallback frameCb = nullptr;
  uint8_t rcChannelIndex_ = MSP_RC_SHUTTER_CH;  // 0-basiert

  ModeRange userModeRanges_[USER_MODE_COUNT] = {};
  uint16_t rcValues_[MAX_RC_CHANNELS] = {};
  uint8_t rcChannelCount_ = 0;
  bool rcValuesValid_ = false;

  void debugRaw(uint8_t b);
  void printFrame(const MspFrame& f);
  static uint8_t crc8(uint8_t crc, uint8_t a);
  void parseModeRanges(const MspFrame& f);
  void cacheRc(const MspFrame& f);
};
