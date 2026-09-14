#include "MspCommandTest.h"

namespace {

struct TestCommand {
  uint8_t cmd;
  const char* name;
};

// Safe/read-only MSP v1 commands known by the current bridge/Betaflight API.
// No SET_*, reboot, erase or other state-changing commands are included.
static const TestCommand commands[] = {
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
  {46, "MSP_LED_STRIP_CONFIG"},
  {48, "MSP_RSSI_CONFIG"},
  {50, "MSP_ADJUSTMENT_RANGES"},
  {52, "MSP_CF_SERIAL_CONFIG"},
  {54, "MSP_VOLTAGE_METER_CONFIG"},
  {56, "MSP_SONAR_ALTITUDE"},
  {58, "MSP_PID_CONTROLLER"},
  {59, "MSP_ARMING_CONFIG"},
  {61, "MSP_RX_MAP"},
  {64, "MSP_REBOOT"},
  {70, "MSP_ADVANCED_CONFIG"},
  {71, "MSP_FILTER_CONFIG"},
  {75, "MSP_PID_ADVANCED"},
  {77, "MSP_SENSOR_ALIGNMENT"},
  {79, "MSP_LED_STRIP_MODECOLOR"},
  {80, "MSP_STATUS_EX"},
  {82, "MSP_UID"},
  {84, "MSP_GPSSVINFO"},
  {86, "MSP_GPSSTATISTICS"},
  {88, "MSP_COMPASS_CONFIG"},
  {90, "MSP_GPS_CONFIG"},
  {92, "MSP_GPS_RESCUE"},
  {94, "MSP_VTX_CONFIG"},
  {96, "MSP_OSD_CONFIG"},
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
  {118, "MSP_BOXIDS"},
  {119, "MSP_SERVO_CONFIGURATIONS"},
  {120, "MSP_MOTOR_3D_CONFIG"},
  {121, "MSP_RC_DEADBAND"},
  {122, "MSP_SENSOR_ALIGNMENT"},
  {124, "MSP_VOLTAGE_METERS"},
  {125, "MSP_CURRENT_METERS"},
  {126, "MSP_BATTERY_STATE"},
  {127, "MSP_MOTOR_CONFIG"},
  {128, "MSP_GPS_RESCUE"},
  {129, "MSP_VTXTABLE_BAND"},
  {130, "MSP_VTXTABLE_CHANNEL"},
  {131, "MSP_VTXTABLE_POWERLEVEL"},
  {132, "MSP_MOTOR_TELEMETRY"},
  {133, "MSP_SIMPLIFIED_TUNING"},
  {134, "MSP_GPS_RESCUE_PROFILE"},
  {135, "MSP_GPS_RESCUE_VARIO"},
  {136, "MSP_STATUS_EX"},
  {137, "MSP_BATTERY_CONFIG"},
  {138, "MSP_BATTERY_STATE"},
  {139, "MSP_VTX_CONFIG"},
  {140, "MSP_ADVANCED_CONFIG"},
  {142, "MSP_CALIBRATION_DATA"},
  {143, "MSP_POSITION_ESTIMATOR"},
  {144, "MSP_POSITION_ESTIMATOR_CONFIG"},
  {145, "MSP_SET_POSITION_ESTIMATOR"},
  {150, "MSP_STATUS_EX"},
  {160, "MSP2_COMMON_MOTOR_MIXER"},
  {164, "MSP2_COMMON_SET_MOTOR_MIXER"},
  {166, "MSP2_COMMON_MOTOR_OUTPUT_REORDERING"},
  {167, "MSP2_COMMON_MOTOR_OUTPUT_REORDERING"},
  {180, "MSP_DISPLAYPORT"},
  {182, "MSP_DISPLAYPORT"},
  {184, "MSP2_COMMON_MOTOR_CONFIG"},
  {187, "MSP2_COMMON_SET_MOTOR_CONFIG"},
  {189, "MSP2_COMMON_MOTOR_TELEMETRY"},
  {230, "MSP2_BLACKBOX_CONFIG"},
  {238, "MSP2_SENSOR_CONFIG"},
  {240, "MSP2_MOTOR_CONFIG"},
  {241, "MSP2_MOTOR_TELEMETRY"},
  {247, "MSP2_COMMON_SERIAL_CONFIG"},
  {253, "MSP2_COMMON_UID"},
  {254, "MSP2_COMMON_MCU_INFO"}
};

constexpr size_t COMMAND_COUNT = sizeof(commands) / sizeof(commands[0]);
constexpr uint32_t RESPONSE_TIMEOUT_MS = 500;
constexpr uint32_t NEXT_COMMAND_DELAY_MS = 50;

MSP* testMsp = nullptr;
size_t currentIndex = 0;
uint32_t commandStartedAt = 0;
uint32_t nextCommandAt = 0;
bool waiting = false;
bool running = false;
uint16_t okCount = 0;
uint16_t timeoutCount = 0;
uint16_t errorCount = 0;

void sendCurrent()
{
  if (!testMsp || currentIndex >= COMMAND_COUNT) return;

  const TestCommand& test = commands[currentIndex];
  Serial.printf("[MSP TEST] #%u/%u CMD=%u %s -> TX\n",
                (unsigned)(currentIndex + 1),
                (unsigned)COMMAND_COUNT,
                (unsigned)test.cmd,
                test.name);

  testMsp->sendV1(test.cmd);
  commandStartedAt = millis();
  waiting = true;
}

void finishTest()
{
  running = false;
  waiting = false;
  Serial.println("[MSP TEST] DONE");
  Serial.printf("[MSP TEST] OK=%u TIMEOUT=%u ERROR=%u TOTAL=%u\n",
                (unsigned)okCount,
                (unsigned)timeoutCount,
                (unsigned)errorCount,
                (unsigned)COMMAND_COUNT);
}

void advance()
{
  ++currentIndex;
  waiting = false;
  if (currentIndex >= COMMAND_COUNT) {
    finishTest();
    return;
  }
  nextCommandAt = millis() + NEXT_COMMAND_DELAY_MS;
}

} // namespace

void mspCommandTestStart(MSP& msp)
{
  testMsp = &msp;
  currentIndex = 0;
  commandStartedAt = 0;
  nextCommandAt = millis();
  waiting = false;
  running = true;
  okCount = 0;
  timeoutCount = 0;
  errorCount = 0;

  Serial.printf("[MSP TEST] START - %u safe/query commands\n",
                (unsigned)COMMAND_COUNT);
}

void mspCommandTestUpdate(MSP& msp)
{
  if (!running || testMsp != &msp) return;

  const uint32_t now = millis();

  if (!waiting) {
    if ((int32_t)(now - nextCommandAt) >= 0) sendCurrent();
    return;
  }

  if (now - commandStartedAt >= RESPONSE_TIMEOUT_MS) {
    const TestCommand& test = commands[currentIndex];
    ++timeoutCount;
    Serial.printf("[MSP TEST] #%u CMD=%u %s <- TIMEOUT\n",
                  (unsigned)(currentIndex + 1),
                  (unsigned)test.cmd,
                  test.name);
    advance();
  }
}

void mspCommandTestHandleFrame(const MspFrame& frame)
{
  if (!running || !frame.valid || !waiting) return;
  if (frame.direction != '>') return;

  const TestCommand& test = commands[currentIndex];
  if (frame.cmd != test.cmd) return;

  ++okCount;
  Serial.printf("[MSP TEST] #%u CMD=%u %s <- RX OK len=%u\n",
                (unsigned)(currentIndex + 1),
                (unsigned)test.cmd,
                test.name,
                (unsigned)frame.size);
  advance();
}

bool mspCommandTestIsRunning()
{
  return running;
}
