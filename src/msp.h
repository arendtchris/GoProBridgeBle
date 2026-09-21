#pragma once

#include <Arduino.h>
#include <HardwareSerial.h>
#include "config.h"
#include "AppSettings.h"

#define MSP_DISPLAYPORT            182
#define MSP_DP_HEARTBEAT           0
#define MSP_DP_RELEASE             1
#define MSP_DP_CLEAR_SCREEN        2
#define MSP_DP_WRITE_STRING         3
#define MSP_DP_DRAW_SCREEN         4
#define MSP_DP_OPTIONS              5
#define MSP_DP_SYS                  6
#define MSP2_SET_TEXT              0x3007

#define MSP2_GP_SET_SETTING         0x4001
#define MSP2_GP_SET_RESULT          0x4002
#define MSP2_GP_GET_SETTINGS        0x4003
#define MSP2_GP_SETTINGS_REPORT     0x4004
#define MSP2TEXT_CUSTOM_MSG_0      7
#define CUSTOM_MSG_MAX_NUM         4

struct MspFrame {
  bool     isV2;
  char     direction;
  uint16_t cmd;
  uint16_t size;
  uint8_t  payload[256];
  uint8_t  checksum;
  bool     valid;
};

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
  State state;
  uint16_t idx;
  MspFrame frame;
  uint8_t checksum;
  static uint8_t crc8_dvb_s2(uint8_t crc, uint8_t a);
};

class MSP {
public:
  explicit MSP(AppSettings& settings, bool debug = false);

  void begin(HardwareSerial& serial, int8_t rxPin, int8_t txPin, uint32_t baud = MSP_BAUD);
  void update();

  void sendV1(uint8_t cmd, const uint8_t* payload = nullptr, uint8_t size = 0);
  void sendV2(uint16_t cmd, const uint8_t* payload = nullptr, uint16_t size = 0);

  void sendDisplayPortWrite(uint8_t row, uint8_t col, uint8_t attribute, const char* text);
  void sendDisplayPortDraw();

  void sendCustomOsd(uint8_t index, const char* text);
  void sendCustomOsdAll(const char* texts[CUSTOM_MSG_MAX_NUM]);

  void sendSetResult(uint8_t settingId, uint8_t status,
                     const uint8_t* value = nullptr, uint8_t valueLen = 0);
  void sendSettingsReport(uint8_t resolution, uint8_t fps);

  static constexpr uint16_t CMD_STATUS      = 101;
  static constexpr uint16_t CMD_RC          = 105;
  static constexpr uint16_t CMD_MODE_RANGES = 34;

  static constexpr uint8_t MODE_USER1 = 0x28;
  static constexpr uint8_t MODE_USER2 = 0x29;
  static constexpr uint8_t MODE_USER3 = 0x2A;
  static constexpr uint8_t MODE_USER4 = 0x2B;
  static constexpr uint8_t USER_MODE_COUNT = 4;
  static constexpr uint8_t MAX_RC_CHANNELS = 16;

  struct ModeRange {
    uint8_t auxChannel = 0;
    uint8_t startStep  = 0;
    uint8_t endStep    = 0;
  };

  bool isStatusFrame(const MspFrame& f) const;
  bool isArmed(const MspFrame& f) const;
  bool isRcFrame(const MspFrame& f) const;

  void requestModeRanges();
  const ModeRange& userModeRange(uint8_t userIndex) const;

  bool isUserModeRangeOverride(uint8_t userIndex) const {
    return userIndex < USER_MODE_COUNT && userModeRangeValid_[userIndex]
        && userModeRangeOverride_[userIndex];
  }

  void printUserModeRanges() const;

  void setUserModeRange(uint8_t userIndex, const ModeRange& range);
  void setUserModeOverride(uint8_t userIndex, const ModeRange& range);
  void clearUserModeOverride(uint8_t userIndex);
  void setUser1ModeRange(const ModeRange& range);

  // Legacy RC shutter selection. This is intentionally an explicit local
  // override, not a replacement for Betaflight's MSP_MODE_RANGES mapping.
  void setRcChannel(uint8_t channel) {
    if (channel < 4 || channel >= MAX_RC_CHANNELS)
      return;
    setUser1ModeRange({(uint8_t)(channel - 4), 32, 48});
  }

  bool isUserModeActive(uint8_t userIndex) const;
  bool auxChannel(uint8_t auxIndex, uint16_t& value) const;
  bool rcChannel(const MspFrame& f, uint16_t& value) const;

  const MspFrame& lastFrame() const { return last; }

  using FrameCallback = void (*)(const MspFrame&);
  void onFrame(FrameCallback cb) { frameCb = cb; }

private:
  AppSettings& settings_;
  HardwareSerial* port = nullptr;
  MspParser parser;
  MspFrame last;
  bool debugEnabled = false;
  bool modeRangeEnabled = false;
  FrameCallback frameCb = nullptr;

  ModeRange userModeRanges_[USER_MODE_COUNT] = {};
  bool userModeRangeValid_[USER_MODE_COUNT] = {};
  bool userModeRangeOverride_[USER_MODE_COUNT] = {};
  uint16_t rcValues_[MAX_RC_CHANNELS] = {};
  uint8_t rcChannelCount_ = 0;
  bool rcValuesValid_ = false;

  void loadSettings();
  void debugRaw(uint8_t b);
  void printFrame(const MspFrame& f);
  static uint8_t crc8(uint8_t crc, uint8_t a);
  void parseModeRanges(const MspFrame& f);
  void cacheRc(const MspFrame& f);
};
