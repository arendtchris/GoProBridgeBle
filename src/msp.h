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

enum class MspCommand : uint16_t {
  MSP_API_VERSION                  = 1,
  MSP_FC_VARIANT                   = 2,
  MSP_FC_VERSION                   = 3,
  MSP_BOARD_INFO                   = 4,
  MSP_BUILD_INFO                   = 5,
  MSP_NAME                         = 10,
  MSP_BATTERY_CONFIG               = 32,
  MSP_MODE_RANGES                  = 34,
  MSP_FEATURE_CONFIG               = 36,
  MSP_BOARD_ALIGNMENT_CONFIG       = 38,
  MSP_CURRENT_METER_CONFIG         = 40,
  MSP_MIXER_CONFIG                 = 42,
  MSP_RX_CONFIG                    = 44,
  MSP_LED_COLORS                   = 46,
  MSP_LED_STRIP_CONFIG              = 48,
  MSP_RSSI_CONFIG                   = 50,
  MSP_ADJUSTMENT_RANGES             = 52,
  MSP_CF_SERIAL_CONFIG              = 54,
  MSP_VOLTAGE_METER_CONFIG          = 56,
  MSP_SONAR_ALTITUDE                = 58,
  MSP_PID_CONTROLLER                = 59,
  MSP_ARMING_CONFIG                 = 61,
  MSP_RX_MAP                        = 64,
  MSP_DATAFLASH_SUMMARY             = 70,
  MSP_DATAFLASH_READ                = 71,
  MSP_FAILSAFE_CONFIG               = 75,
  MSP_RXFAIL_CONFIG                 = 77,
  MSP_SDCARD_SUMMARY                = 79,
  MSP_BLACKBOX_CONFIG               = 80,
  MSP_TRANSPONDER_CONFIG             = 82,
  MSP_OSD_CONFIG                    = 84,
  MSP_OSD_CHAR_READ                 = 86,
  MSP_VTX_CONFIG                    = 88,
  MSP_ADVANCED_CONFIG               = 90,
  MSP_FILTER_CONFIG                 = 92,
  MSP_PID_ADVANCED                  = 94,
  MSP_SENSOR_CONFIG                 = 96,
  MSP_CAMERA_CONTROL                = 98,
  MSP_STATUS                        = 101,
  MSP_RAW_IMU                       = 102,
  MSP_SERVO                          = 103,
  MSP_MOTOR                          = 104,
  MSP_RC                             = 105,
  MSP_RAW_GPS                        = 106,
  MSP_COMP_GPS                       = 107,
  MSP_ATTITUDE                       = 108,
  MSP_ALTITUDE                       = 109,
  MSP_ANALOG                         = 110,
  MSP_RC_TUNING                      = 111,
  MSP_PID                            = 112,
  MSP_BOXNAMES                       = 116,
  MSP_PIDNAMES                       = 117,
  MSP_WP                             = 118,
  MSP_BOXIDS                         = 119,
  MSP_SERVO_CONFIGURATIONS            = 120,
  MSP_NAV_STATUS                      = 121,
  MSP_NAV_CONFIG                      = 122,
  MSP_MOTOR_3D_CONFIG                 = 124,
  MSP_RC_DEADBAND                     = 125,
  MSP_SENSOR_ALIGNMENT                = 126,
  MSP_LED_STRIP_MODECOLOR             = 127,
  MSP_VOLTAGE_METERS                   = 128,
  MSP_CURRENT_METERS                   = 129,
  MSP_BATTERY_STATE                    = 130,
  MSP_MOTOR_CONFIG                     = 131,
  MSP_GPS_CONFIG                       = 132,
  MSP_COMPASS_CONFIG                   = 133,
  MSP_ESC_SENSOR_DATA                  = 134,
  MSP_GPS_RESCUE                       = 135,
  MSP_GPS_RESCUE_PIDS                  = 136,
  MSP_VTXTABLE_BAND                    = 137,
  MSP_VTXTABLE_POWERLEVEL              = 138,
  MSP_MOTOR_TELEMETRY                  = 139,
  MSP_SIMPLIFIED_TUNING                = 140,
  MSP_CALCULATE_SIMPLIFIED_PID         = 142,
  MSP_CALCULATE_SIMPLIFIED_GYRO        = 143,
  MSP_CALCULATE_SIMPLIFIED_DTERM       = 144,
  MSP_VALIDATE_SIMPLIFIED_TUNING       = 145,
  MSP_STATUS_EX                        = 150,
  MSP_UID                             = 160,
  MSP_GPSSVINFO                        = 164,
  MSP_GPSSTATISTICS                    = 166,
  MSP_ATTITUDE_QUATERNION              = 167,
  MSP_OSD_VIDEO_CONFIG                 = 180,
  MSP_DISPLAYPORT                     = 182,
  MSP_BEEPER_CONFIG                    = 184,
  MSP_TX_INFO                          = 187,
  MSP_OSD_CANVAS                       = 189,
  MSP_MULTIPLE_MSP                     = 230,
  MSP_MODE_RANGES_EXTRA                = 238,
  MSP_ACC_TRIM                         = 240,
  MSP_SERVO_MIX_RULES                  = 241,
  MSP_RTC                              = 247,
  MSP_DEBUGMSG                         = 253,
  MSP_DEBUG                            = 254,
};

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
