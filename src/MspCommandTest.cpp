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
  {1, "MSP_API_VERSION"},
  {2, "MSP_FC_VARIANT"},
  {3, "MSP_FC_VERSION"},
  {4, "MSP_BOARD_INFO"},
  {5, "MSP_BUILD_INFO"},
  {10, "MSP_NAME"},
  {32, "MSP_BATTERY_CONFIG"},
  {34, "MSP_MODE_RANGES"},
  {36, "MSP_FEATURE_CONFIG"},
  {38, "MSP_BOARD_ALIGNMENT_CONFIG"},
  {40, "MSP_CURRENT_METER_CONFIG"},
  {42, "MSP_MIXER_CONFIG"},
  {44, "MSP_RX_CONFIG"},
  {46, "MSP_LED_COLORS"},
  {48, "MSP_LED_STRIP_CONFIG"},
  {50, "MSP_RSSI_CONFIG"},
  {52, "MSP_ADJUSTMENT_RANGES"},
  {54, "MSP_CF_SERIAL_CONFIG"},
  {56, "MSP_VOLTAGE_METER_CONFIG"},
  {58, "MSP_SONAR_ALTITUDE"},
  {59, "MSP_PID_CONTROLLER"},
  {61, "MSP_ARMING_CONFIG"},
  {64, "MSP_RX_MAP"},
  {70, "MSP_DATAFLASH_SUMMARY"},
  {71, "MSP_DATAFLASH_READ"},
  {75, "MSP_FAILSAFE_CONFIG"},
  {77, "MSP_RXFAIL_CONFIG"},
  {79, "MSP_SDCARD_SUMMARY"},
  {80, "MSP_BLACKBOX_CONFIG"},
  {82, "MSP_TRANSPONDER_CONFIG"},
  {84, "MSP_OSD_CONFIG"},
  {86, "MSP_OSD_CHAR_READ"},
  {88, "MSP_VTX_CONFIG"},
  {90, "MSP_ADVANCED_CONFIG"},
  {92, "MSP_FILTER_CONFIG"},
  {94, "MSP_PID_ADVANCED"},
  {96, "MSP_SENSOR_CONFIG"},
  {98, "MSP_CAMERA_CONTROL"},
  {101, "MSP_STATUS"},
  {102, "MSP_RAW_IMU"},
  {103, "MSP_SERVO"},
  {104, "MSP_MOTOR"},
  {105, "MSP_RC"},
  {106, "MSP_RAW_GPS"},
  {107, "MSP_COMP_GPS"},
  {108, "MSP_ATTITUDE"},
  {109, "MSP_ALTITUDE"},
  {110, "MSP_ANALOG"},
  {111, "MSP_RC_TUNING"},
  {112, "MSP_PID"},
  {116, "MSP_BOXNAMES"},
  {117, "MSP_PIDNAMES"},
  {118, "MSP_WP"},
  {119, "MSP_BOXIDS"},
  {120, "MSP_SERVO_CONFIGURATIONS"},
  {121, "MSP_NAV_STATUS"},
  {122, "MSP_NAV_CONFIG"},
  {124, "MSP_MOTOR_3D_CONFIG"},
  {125, "MSP_RC_DEADBAND"},
  {126, "MSP_SENSOR_ALIGNMENT"},
  {127, "MSP_LED_STRIP_MODECOLOR"},
  {128, "MSP_VOLTAGE_METERS"},
  {129, "MSP_CURRENT_METERS"},
  {130, "MSP_BATTERY_STATE"},
  {131, "MSP_MOTOR_CONFIG"},
  {132, "MSP_GPS_CONFIG"},
  {133, "MSP_COMPASS_CONFIG"},
  {134, "MSP_ESC_SENSOR_DATA"},
  {135, "MSP_GPS_RESCUE"},
  {136, "MSP_GPS_RESCUE_PIDS"},
  {137, "MSP_VTXTABLE_BAND"},
  {138, "MSP_VTXTABLE_POWERLEVEL"},
  {139, "MSP_MOTOR_TELEMETRY"},
  {140, "MSP_SIMPLIFIED_TUNING"},
  {142, "MSP_CALCULATE_SIMPLIFIED_PID"},
  {143, "MSP_CALCULATE_SIMPLIFIED_GYRO"},
  {144, "MSP_CALCULATE_SIMPLIFIED_DTERM"},
  {145, "MSP_VALIDATE_SIMPLIFIED_TUNING"},
  {150, "MSP_STATUS_EX"},
  {160, "MSP_UID"},
  {164, "MSP_GPSSVINFO"},
  {166, "MSP_GPSSTATISTICS"},
  {167, "MSP_ATTITUDE_QUATERNION"},
  {180, "MSP_OSD_VIDEO_CONFIG"},
  {182, "MSP_DISPLAYPORT"},
  {184, "MSP_BEEPER_CONFIG"},
  {187, "MSP_TX_INFO"},
  {189, "MSP_OSD_CANVAS"},
  {230, "MSP_MULTIPLE_MSP"},
  {238, "MSP_MODE_RANGES_EXTRA"},
  {240, "MSP_ACC_TRIM"},
  {241, "MSP_SERVO_MIX_RULES"},
  {247, "MSP_RTC"},
  {253, "MSP_DEBUGMSG"},
  {254, "MSP_DEBUG"},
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

  runner->sendV1((uint8_t)t.cmd);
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
