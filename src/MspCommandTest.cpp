#include "MspCommandTest.h"

namespace {

struct TestCommand {
  uint16_t cmd;
  const char *name;
};

// Read/query commands from Betaflight's MSP protocol. Commands which can
// change FC state (SET_*, calibration, reboot, EEPROM, etc.) are deliberately
// excluded. Commands which normally require a payload are still queried with
// an empty payload so the FC can prove whether it supports them.
static const TestCommand kCommands[] = {
  {MSP_API_VERSION, "MSP_API_VERSION"},
  {MSP_FC_VARIANT, "MSP_FC_VARIANT"},
  {MSP_FC_VERSION, "MSP_FC_VERSION"},
  {MSP_BOARD_INFO, "MSP_BOARD_INFO"},
  {MSP_BUILD_INFO, "MSP_BUILD_INFO"},
  {MSP_NAME, "MSP_NAME"},
  {MSP_BATTERY_CONFIG, "MSP_BATTERY_CONFIG"},
  {MSP_MODE_RANGES, "MSP_MODE_RANGES"},
  {MSP_FEATURE_CONFIG, "MSP_FEATURE_CONFIG"},
  {MSP_BOARD_ALIGNMENT_CONFIG, "MSP_BOARD_ALIGNMENT_CONFIG"},
  {MSP_CURRENT_METER_CONFIG, "MSP_CURRENT_METER_CONFIG"},
  {MSP_MIXER_CONFIG, "MSP_MIXER_CONFIG"},
  {MSP_RX_CONFIG, "MSP_RX_CONFIG"},
  {MSP_LED_COLORS, "MSP_LED_COLORS"},
  {MSP_LED_STRIP_CONFIG, "MSP_LED_STRIP_CONFIG"},
  {MSP_RSSI_CONFIG, "MSP_RSSI_CONFIG"},
  {MSP_ADJUSTMENT_RANGES, "MSP_ADJUSTMENT_RANGES"},
  {MSP_CF_SERIAL_CONFIG, "MSP_CF_SERIAL_CONFIG"},
  {MSP_VOLTAGE_METER_CONFIG, "MSP_VOLTAGE_METER_CONFIG"},
  {MSP_SONAR_ALTITUDE, "MSP_SONAR_ALTITUDE"},
  {MSP_PID_CONTROLLER, "MSP_PID_CONTROLLER"},
  {MSP_ARMING_CONFIG, "MSP_ARMING_CONFIG"},
  {MSP_RX_MAP, "MSP_RX_MAP"},
  {MSP_DATAFLASH_SUMMARY, "MSP_DATAFLASH_SUMMARY"},
  {MSP_DATAFLASH_READ, "MSP_DATAFLASH_READ"},
  {MSP_FAILSAFE_CONFIG, "MSP_FAILSAFE_CONFIG"},
  {MSP_RXFAIL_CONFIG, "MSP_RXFAIL_CONFIG"},
  {MSP_SDCARD_SUMMARY, "MSP_SDCARD_SUMMARY"},
  {MSP_BLACKBOX_CONFIG, "MSP_BLACKBOX_CONFIG"},
  {MSP_TRANSPONDER_CONFIG, "MSP_TRANSPONDER_CONFIG"},
  {MSP_OSD_CONFIG, "MSP_OSD_CONFIG"},
  {MSP_OSD_CHAR_READ, "MSP_OSD_CHAR_READ"},
  {MSP_VTX_CONFIG, "MSP_VTX_CONFIG"},
  {MSP_ADVANCED_CONFIG, "MSP_ADVANCED_CONFIG"},
  {MSP_FILTER_CONFIG, "MSP_FILTER_CONFIG"},
  {MSP_PID_ADVANCED, "MSP_PID_ADVANCED"},
  {MSP_SENSOR_CONFIG, "MSP_SENSOR_CONFIG"},
  {MSP_CAMERA_CONTROL, "MSP_CAMERA_CONTROL"},
  {MSP_STATUS, "MSP_STATUS"},
  {MSP_RAW_IMU, "MSP_RAW_IMU"},
  {MSP_SERVO, "MSP_SERVO"},
  {MSP_MOTOR, "MSP_MOTOR"},
  {MSP_RC, "MSP_RC"},
  {MSP_RAW_GPS, "MSP_RAW_GPS"},
  {MSP_COMP_GPS, "MSP_COMP_GPS"},
  {MSP_ATTITUDE, "MSP_ATTITUDE"},
  {MSP_ALTITUDE, "MSP_ALTITUDE"},
  {MSP_ANALOG, "MSP_ANALOG"},
  {MSP_RC_TUNING, "MSP_RC_TUNING"},
  {MSP_PID, "MSP_PID"},
  {MSP_BOXNAMES, "MSP_BOXNAMES"},
  {MSP_PIDNAMES, "MSP_PIDNAMES"},
  {MSP_WP, "MSP_WP"},
  {MSP_BOXIDS, "MSP_BOXIDS"},
  {MSP_SERVO_CONFIGURATIONS, "MSP_SERVO_CONFIGURATIONS"},
  {MSP_NAV_STATUS, "MSP_NAV_STATUS"},
  {MSP_NAV_CONFIG, "MSP_NAV_CONFIG"},
  {MSP_MOTOR_3D_CONFIG, "MSP_MOTOR_3D_CONFIG"},
  {MSP_RC_DEADBAND, "MSP_RC_DEADBAND"},
  {MSP_SENSOR_ALIGNMENT, "MSP_SENSOR_ALIGNMENT"},
  {MSP_LED_STRIP_MODECOLOR, "MSP_LED_STRIP_MODECOLOR"},
  {MSP_VOLTAGE_METERS, "MSP_VOLTAGE_METERS"},
  {MSP_CURRENT_METERS, "MSP_CURRENT_METERS"},
  {MSP_BATTERY_STATE, "MSP_BATTERY_STATE"},
  {MSP_MOTOR_CONFIG, "MSP_MOTOR_CONFIG"},
  {MSP_GPS_CONFIG, "MSP_GPS_CONFIG"},
  {MSP_COMPASS_CONFIG, "MSP_COMPASS_CONFIG"},
  {MSP_ESC_SENSOR_DATA, "MSP_ESC_SENSOR_DATA"},
  {MSP_GPS_RESCUE, "MSP_GPS_RESCUE"},
  {MSP_GPS_RESCUE_PIDS, "MSP_GPS_RESCUE_PIDS"},
  {MSP_VTXTABLE_BAND, "MSP_VTXTABLE_BAND"},
  {MSP_VTXTABLE_POWERLEVEL, "MSP_VTXTABLE_POWERLEVEL"},
  {MSP_MOTOR_TELEMETRY, "MSP_MOTOR_TELEMETRY"},
  {MSP_SIMPLIFIED_TUNING, "MSP_SIMPLIFIED_TUNING"},
  {MSP_CALCULATE_SIMPLIFIED_PID, "MSP_CALCULATE_SIMPLIFIED_PID"},
  {MSP_CALCULATE_SIMPLIFIED_GYRO, "MSP_CALCULATE_SIMPLIFIED_GYRO"},
  {MSP_CALCULATE_SIMPLIFIED_DTERM, "MSP_CALCULATE_SIMPLIFIED_DTERM"},
  {MSP_VALIDATE_SIMPLIFIED_TUNING, "MSP_VALIDATE_SIMPLIFIED_TUNING"},
  {MSP_STATUS_EX, "MSP_STATUS_EX"},
  {MSP_UID, "MSP_UID"},
  {MSP_GPSSVINFO, "MSP_GPSSVINFO"},
  {MSP_GPSSTATISTICS, "MSP_GPSSTATISTICS"},
  {MSP_ATTITUDE_QUATERNION, "MSP_ATTITUDE_QUATERNION"},
  {MSP_OSD_VIDEO_CONFIG, "MSP_OSD_VIDEO_CONFIG"},
  {MSP_DISPLAYPORT, "MSP_DISPLAYPORT"},
  {MSP_BEEPER_CONFIG, "MSP_BEEPER_CONFIG"},
  {MSP_TX_INFO, "MSP_TX_INFO"},
  {MSP_OSD_CANVAS, "MSP_OSD_CANVAS"},
  {MSP_MULTIPLE_MSP, "MSP_MULTIPLE_MSP"},
  {MSP_MODE_RANGES_EXTRA, "MSP_MODE_RANGES_EXTRA"},
  {MSP_ACC_TRIM, "MSP_ACC_TRIM"},
  {MSP_SERVO_MIX_RULES, "MSP_SERVO_MIX_RULES"},
  {MSP_RTC, "MSP_RTC"},
  {MSP_DEBUGMSG, "MSP_DEBUGMSG"},
  {MSP_DEBUG, "MSP_DEBUG"},
};

static constexpr uint32_t RESPONSE_TIMEOUT_MS = 500;
static constexpr uint32_t GAP_MS = 20;

static bool active = false;
static bool waiting = false;
static size_t index = 0;
static uint32_t deadline = 0;
static uint32_t nextSendAt = 0;
static uint16_t okCount = 0;
static uint16_t timeoutCount = 0;
static MSP *runner = nullptr;

static constexpr size_t commandCount = sizeof(kCommands) / sizeof(kCommands[0]);

static void sendCurrent()
{
  if (!runner || index >= commandCount)
    return;

  const TestCommand &t = kCommands[index];
  Serial.printf("[MSP TEST] #%u/%u CMD=%u %s -> TX\n",
                (unsigned)(index + 1), (unsigned)commandCount,
                (unsigned)t.cmd, t.name);

  runner->requestV1((uint8_t)t.cmd);
  waiting = true;
  deadline = millis() + RESPONSE_TIMEOUT_MS;
}

static void finish()
{
  active = false;
  waiting = false;
  Serial.printf("[MSP TEST] DONE  OK=%u  TIMEOUT=%u  TOTAL=%u\n",
                (unsigned)okCount,
                (unsigned)timeoutCount,
                (unsigned)commandCount);
}

} // namespace

void mspTestStart(MSP &msp)
{
  if (active)
  {
    Serial.println("[MSP TEST] already running");
    return;
  }

  runner = &msp;
  active = true;
  waiting = false;
  index = 0;
  okCount = 0;
  timeoutCount = 0;
  nextSendAt = millis() + GAP_MS;

  Serial.printf("\n[MSP TEST] START – %u safe/query commands\n",
                (unsigned)commandCount);
  Serial.println("[MSP TEST] ESP sends one request and waits for the FC reply before continuing.");
}

void mspTestUpdate(MSP &msp)
{
  if (!active || runner != &msp)
    return;

  const uint32_t now = millis();

  if (!waiting)
  {
    if ((int32_t)(now - nextSendAt) >= 0)
      sendCurrent();
    return;
  }

  if ((int32_t)(now - deadline) >= 0)
  {
    const TestCommand &t = kCommands[index];
    Serial.printf("[MSP TEST] #%u CMD=%u %s <- TIMEOUT (no FC reply in %ums)\n",
                  (unsigned)(index + 1), (unsigned)t.cmd, t.name,
                  (unsigned)RESPONSE_TIMEOUT_MS);
    timeoutCount++;
    waiting = false;
    index++;
    if (index >= commandCount)
      finish();
    else
      nextSendAt = now + GAP_MS;
  }
}

bool mspTestHandleFrame(const MspFrame &f)
{
  if (!active || !waiting || index >= commandCount)
    return false;

  const TestCommand &t = kCommands[index];

  // Ignore unrelated frames. The normal bridge callback can still process them.
  if (f.cmd != t.cmd)
    return false;

  waiting = false;

  if (f.valid && f.direction == '>')
  {
    okCount++;
    Serial.printf("[MSP TEST] #%u CMD=%u %s <- RX OK  len=%u\n",
                  (unsigned)(index + 1), (unsigned)t.cmd, t.name,
                  (unsigned)f.size);
  }
  else
  {
    timeoutCount++;
    Serial.printf("[MSP TEST] #%u CMD=%u %s <- RX INVALID\n",
                  (unsigned)(index + 1), (unsigned)t.cmd, t.name);
  }

  index++;
  if (index >= commandCount)
    finish();
  else
    nextSendAt = millis() + GAP_MS;

  return true;
}

bool mspTestIsRunning()
{
  return active;
}
