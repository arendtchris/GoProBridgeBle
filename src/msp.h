#pragma once

#include <Arduino.h>
#include <HardwareSerial.h>
#include "config.h"
#include "AppSettings.h"

// MSP V1 commands
#define MSP_API_VERSION                 0x01
#define MSP_FC_VARIANT                  0x02
#define MSP_FC_VERSION                  0x03
#define MSP_BOARD_INFO                  0x04
#define MSP_BUILD_INFO                  0x05
#define MSP_NAME                        0x0A
#define MSP_BATTERY_CONFIG              0x20
#define MSP_MODE_RANGES                 0x22
#define MSP_FEATURE_CONFIG              0x24
#define MSP_BOARD_ALIGNMENT_CONFIG      0x26
#define MSP_CURRENT_METER_CONFIG        0x28
#define MSP_MIXER_CONFIG                0x2A
#define MSP_RX_CONFIG                   0x2C
#define MSP_LED_COLORS                  0x2E
#define MSP_LED_STRIP_CONFIG            0x30
#define MSP_RSSI_CONFIG                 0x32
#define MSP_ADJUSTMENT_RANGES           0x34
#define MSP_CF_SERIAL_CONFIG             0x36
#define MSP_VOLTAGE_METER_CONFIG        0x38
#define MSP_SONAR_ALTITUDE              0x3A
#define MSP_PID_CONTROLLER              0x3B
#define MSP_ARMING_CONFIG               0x3D
#define MSP_RX_MAP                      0x40
#define MSP_DATAFLASH_SUMMARY           0x46
#define MSP_DATAFLASH_READ              0x47
#define MSP_FAILSAFE_CONFIG             0x4B
#define MSP_RXFAIL_CONFIG               0x4D
#define MSP_SDCARD_SUMMARY              0x4F
#define MSP_BLACKBOX_CONFIG             0x50
#define MSP_TRANSPONDER_CONFIG          0x52
#define MSP_OSD_CONFIG                  0x54
#define MSP_OSD_CHAR_READ               0x56
#define MSP_VTX_CONFIG                  0x58
#define MSP_ADVANCED_CONFIG             0x5A
#define MSP_FILTER_CONFIG               0x5C
#define MSP_PID_ADVANCED                0x5E
#define MSP_SENSOR_CONFIG               0x60
#define MSP_CAMERA_CONTROL              0x62
#define MSP_STATUS                      0x65
#define MSP_RAW_IMU                     0x66
#define MSP_SERVO                       0x67
#define MSP_MOTOR                       0x68
#define MSP_RC                          0x69
#define MSP_RAW_GPS                     0x6A
#define MSP_COMP_GPS                    0x6B
#define MSP_ATTITUDE                    0x6C
#define MSP_ALTITUDE                    0x6D
#define MSP_ANALOG                      0x6E
#define MSP_RC_TUNING                   0x6F
#define MSP_PID                         0x70
#define MSP_BOXNAMES                    0x74
#define MSP_PIDNAMES                    0x75
#define MSP_WP                          0x76
#define MSP_BOXIDS                      0x77
#define MSP_SERVO_CONFIGURATIONS        0x78
#define MSP_NAV_STATUS                  0x79
#define MSP_NAV_CONFIG                  0x7A
#define MSP_MOTOR_3D_CONFIG             0x7C
#define MSP_RC_DEADBAND                 0x7D
#define MSP_SENSOR_ALIGNMENT            0x7E
#define MSP_LED_STRIP_MODECOLOR         0x7F
#define MSP_VOLTAGE_METERS              0x80
#define MSP_CURRENT_METERS              0x81
#define MSP_BATTERY_STATE               0x82
#define MSP_MOTOR_CONFIG                0x83
#define MSP_GPS_CONFIG                  0x84
#define MSP_COMPASS_CONFIG              0x85
#define MSP_ESC_SENSOR_DATA             0x86
#define MSP_GPS_RESCUE                  0x87
#define MSP_GPS_RESCUE_PIDS             0x88
#define MSP_VTXTABLE_BAND               0x89
#define MSP_VTXTABLE_POWERLEVEL         0x8A
#define MSP_MOTOR_TELEMETRY             0x8B
#define MSP_SIMPLIFIED_TUNING           0x8C
#define MSP_CALCULATE_SIMPLIFIED_PID    0x8E
#define MSP_CALCULATE_SIMPLIFIED_GYRO   0x8F
#define MSP_CALCULATE_SIMPLIFIED_DTERM  0x90
#define MSP_VALIDATE_SIMPLIFIED_TUNING  0x91
#define MSP_STATUS_EX                   0x96
#define MSP_UID                         0xA0
#define MSP_GPSSVINFO                   0xA4
#define MSP_GPSSTATISTICS               0xA6
#define MSP_ATTITUDE_QUATERNION         0xA7
#define MSP_OSD_VIDEO_CONFIG            0xB4
#define MSP_DISPLAYPORT                 0xB6
#define MSP_BEEPER_CONFIG               0xB8
#define MSP_TX_INFO                     0xBB
#define MSP_OSD_CANVAS                  0xBD
#define MSP_MULTIPLE_MSP                0xE6
#define MSP_MODE_RANGES_EXTRA           0xEE
#define MSP_ACC_TRIM                    0xF0
#define MSP_SERVO_MIX_RULES             0xF1
#define MSP_RTC                         0xF7
#define MSP_DEBUGMSG                    0xFD
#define MSP_DEBUG                      0xFE

// MSP DisplayPort subcommands
#define MSP_DP_HEARTBEAT                0x00
#define MSP_DP_RELEASE                  0x01
#define MSP_DP_CLEAR_SCREEN             0x02
#define MSP_DP_WRITE_STRING             0x03
#define MSP_DP_DRAW_SCREEN              0x04
#define MSP_DP_OPTIONS                  0x05
#define MSP_DP_SYS                      0x06

// MSP V2 commands
#define MSP2_SET_TEXT                   0x3007
#define MSP2_GP_SET_SETTING             0x4001
#define MSP2_GP_SET_RESULT              0x4002
#define MSP2_GP_GET_SETTINGS            0x4003
#define MSP2_GP_SETTINGS_REPORT         0x4004
#define MSP2_GP_GET_SETTING_CAPABILITIES 0x4005
#define MSP2_GP_SETTING_CAPABILITIES_REPORT 0x4006

#define MSP2TEXT_CUSTOM_MSG_0           0x07
#define CUSTOM_MSG_MAX_NUM              0x04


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
  // Setzt den Parser in den Zustand zum Suchen nach einem neuen MSP-Frame.
  MspParser();
  // Verwirft den unvollständigen Frame und setzt alle Parserfelder zurück.
  void reset();
  // Übergibt ein Byte; true bedeutet, dass ein vollständiger Frame in `out` liegt.
  bool feed(uint8_t b, MspFrame& out);

private:
  // Aktualisiert die MSP-v2-Prüfsumme nach DVB-S2.
  enum State {
    IDLE, HEADER_START, HEADER_M, HEADER_DIR,
    HEADER_SIZE, HEADER_SIZE_H, HEADER_CMD, HEADER_CMD_H,
    PAYLOAD, CHECKSUM
  };
  // Bindet die MSP-Instanz an Einstellungen und den optionalen Debug-Modus.
  State state;
  uint16_t idx;
  // Initialisiert den UART und setzt Parser-, RC- und USER-Modus-Zustand zurück.
  MspFrame frame;
  // Liest UART-Daten, parst Frames und aktualisiert interne Caches.
  uint8_t checksum;
  // Sendet eine MSP-v1-Anfrage mit optionalem Payload.
  static uint8_t crc8_dvb_s2(uint8_t crc, uint8_t a);
  // Sendet eine MSP-v1-Antwort mit optionalem Payload.
};

  // Sendet eine MSP-v2-Anfrage mit optionalem Payload.
class MSP {
  // Sendet eine MSP-v2-Antwort mit optionalem Payload.
public:
  explicit MSP(AppSettings& settings, bool debug = false);
  // Sendet einen DisplayPort-Text an eine bestimmte Zeile und Spalte.

  // Sendet den DisplayPort-Befehl zum Zeichnen des vorbereiteten Bildschirms.
  void begin(HardwareSerial& serial, int8_t rxPin, int8_t txPin, uint32_t baud = MSP_BAUD);
  void update();
  // Aktualisiert eine einzelne benutzerdefinierte OSD-Zeile per MSP-v2.
  void requestV1(uint8_t cmd, const uint8_t* payload = nullptr, uint8_t size = 0);
  // Aktualisiert alle nichtleeren benutzerdefinierten OSD-Zeilen.
  void responseV1(uint8_t cmd, const uint8_t* payload = nullptr, uint8_t size = 0);
  
  // Meldet ein GoPro-Setting-Ergebnis einschließlich optionalem Rückgabewert.
  void requestV2(uint16_t cmd, const uint8_t* payload = nullptr, uint16_t size = 0);
  // Meldet den aktuellen Wert einer GoPro-Einstellung an den Flight Controller.
  void responseV2(uint16_t cmd, const uint8_t* payload = nullptr, uint16_t size = 0);
  // Meldet die unterstützten Werte einer GoPro-Einstellung.

  void sendDisplayPortWrite(uint8_t row, uint8_t col, uint8_t attribute, const char* text);
  void sendDisplayPortDraw();

  void sendCustomOsd(uint8_t index, const char* text);
  void sendCustomOsdAll(const char* texts[CUSTOM_MSG_MAX_NUM]);

  void sendSetResult(uint8_t settingId, uint8_t status, const uint8_t* value = nullptr, uint8_t valueLen = 0);
  void sendSettingsReport(uint8_t settingId, uint8_t settingValue);
  void sendSettingCapabilitiesReport(uint8_t settingId, const uint8_t* values, uint8_t count);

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

  // Prüft Gültigkeit, Befehl und Mindestlänge eines MSP_STATUS-Frames.
  bool isStatusFrame(const MspFrame& f) const;
  // Liest den ARM-Status aus einem gültigen MSP_STATUS-Frame.
  bool isArmed(const MspFrame& f) const;
  // Prüft, ob ein gültiger RC-Frame mit mindestens einem Kanal vorliegt.
  bool isRcFrame(const MspFrame& f) const;

  /** Feed RC frame from external parser (KISS passthrough). */
  // Übernimmt einen extern geparsten RC-Frame in den internen Kanal-Cache.
  void applyRcFrame(const MspFrame& f);

  // Fragt MSP_MODE_RANGES an, sofern noch keine gültige Antwort vorliegt.
  void requestModeRanges();
  /** True after a valid MSP_MODE_RANGES response was received. */
  // Meldet, ob eine gültige Antwort auf MSP_MODE_RANGES eingetroffen ist.
  bool modeRangesReceived() const { return modeRangesReceived_; }
  // Liefert den gespeicherten Bereich oder einen leeren Bereich bei ungültigem Index.
  const ModeRange& userModeRange(uint8_t userIndex) const;

  // Prüft, ob ein gültiger USER-Bereich aus einer Terminal-Überschreibung stammt.
  bool isUserModeRangeOverride(uint8_t userIndex) const {
    return userIndex < USER_MODE_COUNT && userModeRangeValid_[userIndex]
        && userModeRangeOverride_[userIndex];
  }

  // Gibt alle verfügbaren USER-Bereiche samt Quelle und aktuellem RC-Zustand aus.
  void printUserModeRanges() const;

  // Setzt einen flüchtigen USER-Bereich, sofern Kanal und Schritte gültig sind.
  void setUserModeRange(uint8_t userIndex, const ModeRange& range);
  // Setzt und persistiert eine Terminal-Überschreibung des USER-Bereichs.
  void setUserModeOverride(uint8_t userIndex, const ModeRange& range);
  // Entfernt die Überschreibung und fordert den FC-Bereich erneut an.
  void clearUserModeOverride(uint8_t userIndex);
  
  // Prüft, ob der aktuelle RC-Wert im Bereich des angegebenen USER-Modus liegt.
  bool isUserModeActive(uint8_t userIndex) const;
  
  static uint8_t getActivePresetSlot();


  // Liest einen AUX-Kanal aus dem zuletzt gecachten RC-Frame.
  bool auxChannel(uint8_t auxIndex, uint16_t& value) const;
  // Liest den für USER1 konfigurierten AUX-Kanal aus einem übergebenen RC-Frame.
  bool rcChannel(const MspFrame& f, uint16_t& value) const;

  // Liefert den zuletzt vom Parser ausgegebenen Frame.
  const MspFrame& lastFrame() const { return last; }

  using FrameCallback = void (*)(const MspFrame&);
  // Registriert den Callback für jeden vollständig geparsten Frame.
  void onFrame(FrameCallback cb) { frameCb = cb; }

private:
  AppSettings& settings_;
  HardwareSerial* port = nullptr;
  MspParser parser;
  MspFrame last;
  bool debugEnabled = false;
  bool modeRangesReceived_ = false;
  FrameCallback frameCb = nullptr;

  ModeRange userModeRanges_[USER_MODE_COUNT] = {};
  bool userModeRangeValid_[USER_MODE_COUNT] = {};
  bool userModeRangeOverride_[USER_MODE_COUNT] = {};
  uint16_t rcValues_[MAX_RC_CHANNELS] = {};
  uint8_t rcChannelCount_ = 0;
  bool rcValuesValid_ = false;

  // Serialisiert und sendet einen MSP-v1-Frame mit angegebener Richtung.
  void messageV1(uint8_t cmd, const uint8_t* payload, uint8_t size, char direction);
  // Serialisiert und sendet einen MSP-v2-Frame mit angegebener Richtung.
  void messageV2(uint16_t cmd, const uint8_t* payload, uint16_t size, char direction);

  // Lädt persistierte USER-Bereichsüberschreibungen in den Laufzeitzustand.
  void loadSettings();
  // Sammelt eingehende Bytes für eine rohe serielle Debug-Zeile.
  void debugRaw(uint8_t b);
  // Gibt einen MSP-Frame und erkannte Status-/RC-/DisplayPort-Daten aus.
  void printFrame(const MspFrame& f);
  // Aktualisiert die Prüfsumme eines MSP-v2-Frames.
  static uint8_t crc8(uint8_t crc, uint8_t a);
  // Übernimmt USER-Bereiche aus einer gültigen MSP_MODE_RANGES-Antwort.
  void parseModeRanges(const MspFrame& f);
  // Kopiert gültige RC-Kanalwerte in den internen Cache.
  void cacheRc(const MspFrame& f);
};
