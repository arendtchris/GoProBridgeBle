#include "MspSequentialQueryTest.h"

namespace {

struct TestCommand {
  uint8_t cmd;
  const char* name;
};

// MSP v1 read/query commands only. No reboot or SET_* command is sent.
static const TestCommand commands[] = {
  {1, "MSP_API_VERSION"}, {2, "MSP_FC_VARIANT"}, {3, "MSP_FC_VERSION"},
  {4, "MSP_BOARD_INFO"}, {5, "MSP_BUILD_INFO"}, {10, "MSP_NAME"},
  {32, "MSP_BATTERY_CONFIG"}, {34, "MSP_MODE_RANGES"}, {36, "MSP_FEATURE_CONFIG"},
  {38, "MSP_BOARD_ALIGNMENT_CONFIG"}, {40, "MSP_CURRENT_METER_CONFIG"},
  {42, "MSP_MIXER_CONFIG"}, {44, "MSP_RX_CONFIG"}, {46, "MSP_LED_STRIP_CONFIG"},
  {48, "MSP_RSSI_CONFIG"}, {50, "MSP_ADJUSTMENT_RANGES"}, {52, "MSP_CF_SERIAL_CONFIG"},
  {54, "MSP_VOLTAGE_METER_CONFIG"}, {56, "MSP_SONAR_ALTITUDE"}, {58, "MSP_PID_CONTROLLER"},
  {59, "MSP_ARMING_CONFIG"}, {61, "MSP_RX_MAP"}, {70, "MSP_ADVANCED_CONFIG"},
  {71, "MSP_FILTER_CONFIG"}, {75, "MSP_PID_ADVANCED"}, {77, "MSP_SENSOR_ALIGNMENT"},
  {79, "MSP_LED_STRIP_MODECOLOR"}, {80, "MSP_STATUS_EX"}, {82, "MSP_UID"},
  {84, "MSP_GPSSVINFO"}, {86, "MSP_GPSSTATISTICS"}, {88, "MSP_COMPASS_CONFIG"},
  {90, "MSP_GPS_CONFIG"}, {92, "MSP_GPS_RESCUE"}, {94, "MSP_VTX_CONFIG"},
  {96, "MSP_OSD_CONFIG"}, {101, "MSP_STATUS"}, {102, "MSP_RAW_IMU"},
  {103, "MSP_SERVO"}, {104, "MSP_MOTOR"}, {105, "MSP_RC"}, {106, "MSP_RAW_GPS"},
  {107, "MSP_COMP_GPS"}, {108, "MSP_ATTITUDE"}, {109, "MSP_ALTITUDE"}, {110, "MSP_ANALOG"},
  {111, "MSP_RC_TUNING"}, {112, "MSP_PID"}, {116, "MSP_BOXNAMES"}, {117, "MSP_PIDNAMES"},
  {118, "MSP_BOXIDS"}, {119, "MSP_SERVO_CONFIGURATIONS"}, {120, "MSP_MOTOR_3D_CONFIG"},
  {121, "MSP_RC_DEADBAND"}, {122, "MSP_SENSOR_ALIGNMENT"}, {124, "MSP_VOLTAGE_METERS"},
  {125, "MSP_CURRENT_METERS"}, {126, "MSP_BATTERY_STATE"}, {127, "MSP_MOTOR_CONFIG"},
  {128, "MSP_GPS_RESCUE"}, {129, "MSP_VTXTABLE_BAND"}, {130, "MSP_VTXTABLE_CHANNEL"},
  {131, "MSP_VTXTABLE_POWERLEVEL"}, {132, "MSP_MOTOR_TELEMETRY"}, {133, "MSP_SIMPLIFIED_TUNING"},
  {134, "MSP_GPS_RESCUE_PROFILE"}, {135, "MSP_GPS_RESCUE_VARIO"}, {136, "MSP_STATUS_EX"},
  {137, "MSP_BATTERY_CONFIG"}, {138, "MSP_BATTERY_STATE"}, {139, "MSP_VTX_CONFIG"},
  {140, "MSP_ADVANCED_CONFIG"}, {142, "MSP_CALIBRATION_DATA"}, {143, "MSP_POSITION_ESTIMATOR"},
  {144, "MSP_POSITION_ESTIMATOR_CONFIG"}, {150, "MSP_STATUS_EX"}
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

uint16_t readU16(const uint8_t* p)
{
  return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

int16_t readS16(const uint8_t* p)
{
  return (int16_t)readU16(p);
}

uint32_t readU32(const uint8_t* p)
{
  return (uint32_t)p[0] |
         ((uint32_t)p[1] << 8) |
         ((uint32_t)p[2] << 16) |
         ((uint32_t)p[3] << 24);
}

void printPayloadHex(const MspFrame& frame)
{
  Serial.print("   PAYLOAD: ");
  for (uint16_t i = 0; i < frame.size; ++i) {
    Serial.printf("%02X", frame.payload[i]);
    if (i + 1 < frame.size) Serial.print(' ');
  }
  Serial.println();
}

void printPayloadAscii(const MspFrame& frame)
{
  if (frame.size == 0) return;

  bool printable = true;
  for (uint16_t i = 0; i < frame.size; ++i) {
    const uint8_t c = frame.payload[i];
    if (c != 0 && (c < 32 || c > 126)) {
      printable = false;
      break;
    }
  }

  if (!printable) return;

  Serial.print("   ASCII:   ");
  Serial.print('"');
  for (uint16_t i = 0; i < frame.size; ++i) {
    const char c = (char)frame.payload[i];
    if (c == 0) break;
    Serial.print(c);
  }
  Serial.println('"');
}

void decodeKnownPayload(const TestCommand& test, const MspFrame& frame)
{
  const uint8_t* p = frame.payload;
  const uint16_t n = frame.size;

  switch (test.cmd) {
    case 1: // MSP_API_VERSION
      if (n >= 3) {
        Serial.printf("   API:      protocol=%u version=%u.%u\n",
                      (unsigned)p[0], (unsigned)p[1], (unsigned)p[2]);
      }
      break;

    case 2: // MSP_FC_VARIANT
      printPayloadAscii(frame);
      break;

    case 3: // MSP_FC_VERSION
      if (n >= 3) {
        Serial.printf("   FC:       version=%u.%u.%u\n",
                      (unsigned)p[0], (unsigned)p[1], (unsigned)p[2]);
      }
      break;

    case 10: // MSP_NAME
      printPayloadAscii(frame);
      break;

    case 101: // MSP_STATUS
      if (n >= 11) {
        const uint16_t cycleTime = readU16(&p[0]);
        const uint16_t i2cErrors = readU16(&p[2]);
        const uint16_t sensors = readU16(&p[4]);
        const uint32_t flags = readU32(&p[6]);
        const uint8_t currentProfile = p[10];
        const uint8_t userFlags = (uint8_t)((flags >> 24) & 0x0F);

        Serial.printf("   STATUS:   cycle=%u i2c=%u sensors=0x%04X flags=0x%08lX profile=%u\n",
                      (unsigned)cycleTime,
                      (unsigned)i2cErrors,
                      (unsigned)sensors,
                      (unsigned long)flags,
                      (unsigned)currentProfile);
        Serial.printf("   USER:     USER1=%s USER2=%s USER3=%s USER4=%s\n",
                      (userFlags & 0x01) ? "ON" : "OFF",
                      (userFlags & 0x02) ? "ON" : "OFF",
                      (userFlags & 0x04) ? "ON" : "OFF",
                      (userFlags & 0x08) ? "ON" : "OFF");
      } else {
        Serial.printf("   STATUS:   payload too short for standard decode (%u bytes)\n",
                      (unsigned)n);
      }
      break;

    case 105: // MSP_RC
      if (n >= 2) {
        Serial.print("   RC:       ");
        const uint8_t channelCount = (uint8_t)(n / 2);
        for (uint8_t i = 0; i < channelCount; ++i) {
          if (i) Serial.print(' ');
          Serial.printf("CH%u=%u", (unsigned)(i + 1), (unsigned)readU16(&p[i * 2]));
        }
        Serial.println();
      }
      break;

    case 108: // MSP_ATTITUDE
      if (n >= 6) {
        Serial.printf("   ATTITUDE: roll=%d pitch=%d yaw=%d\n",
                      (int)readS16(&p[0]), (int)readS16(&p[2]), (int)readS16(&p[4]));
      }
      break;

    case 109: // MSP_ALTITUDE
      if (n >= 4) {
        Serial.printf("   ALTITUDE: altitude=%ld vario=%d\n",
                      (long)readU32(&p[0]),
                      n >= 6 ? (int)readS16(&p[4]) : 0);
      }
      break;

    case 110: // MSP_ANALOG
      if (n >= 7) {
        Serial.printf("   ANALOG:   voltage=%u battery=%u rssi=%u current=%d capacity=%u\n",
                      (unsigned)p[0],
                      (unsigned)p[1],
                      (unsigned)p[2],
                      (int)readS16(&p[3]),
                      (unsigned)readU16(&p[5]));
      }
      break;

    case 116: // MSP_BOXNAMES
    case 117: // MSP_PIDNAMES
      printPayloadAscii(frame);
      break;

    case 118: // MSP_BOXIDS
      if (n > 0) {
        Serial.print("   BOX IDS:  ");
        for (uint16_t i = 0; i < n; ++i) {
          if (i) Serial.print(' ');
          Serial.printf("%u", (unsigned)p[i]);
        }
        Serial.println();
      }
      break;

    case 61: // MSP_RX_MAP
      if (n >= 16) {
        Serial.print("   RX MAP:   ");
        for (uint8_t i = 0; i < 16; ++i) {
          if (i) Serial.print(' ');
          Serial.printf("%u", (unsigned)p[i]);
        }
        Serial.println();
      }
      break;

    case 82: // MSP_UID
      if (n >= 12) {
        Serial.printf("   UID:      %02X%02X%02X%02X-%02X%02X%02X%02X-%02X%02X%02X%02X\n",
                      p[0], p[1], p[2], p[3],
                      p[4], p[5], p[6], p[7],
                      p[8], p[9], p[10], p[11]);
      }
      break;

    default:
      break;
  }
}

void printResponse(const TestCommand& test, const MspFrame& frame)
{
  Serial.printf("[MSP TEST] #%u CMD=%u %s <- RX OK len=%u\n",
                (unsigned)(currentIndex + 1), (unsigned)test.cmd,
                test.name, (unsigned)frame.size);
  printPayloadHex(frame);
  printPayloadAscii(frame);
  decodeKnownPayload(test, frame);
}

void sendCurrent()
{
  const TestCommand& test = commands[currentIndex];
  Serial.printf("[MSP TEST] #%u/%u CMD=%u %s -> TX\n",
                (unsigned)(currentIndex + 1), (unsigned)COMMAND_COUNT,
                (unsigned)test.cmd, test.name);
  testMsp->sendV1(test.cmd);
  commandStartedAt = millis();
  waiting = true;
}

void advance()
{
  ++currentIndex;
  waiting = false;
  if (currentIndex >= COMMAND_COUNT) {
    running = false;
    Serial.printf("[MSP TEST] DONE OK=%u TIMEOUT=%u TOTAL=%u\n",
                  (unsigned)okCount, (unsigned)timeoutCount, (unsigned)COMMAND_COUNT);
    return;
  }
  nextCommandAt = millis() + NEXT_COMMAND_DELAY_MS;
}

} // namespace

void mspSequentialTestStart(MSP& msp)
{
  testMsp = &msp;
  currentIndex = 0;
  commandStartedAt = 0;
  nextCommandAt = millis();
  waiting = false;
  running = true;
  okCount = 0;
  timeoutCount = 0;
  Serial.printf("[MSP TEST] START - %u read/query commands\n", (unsigned)COMMAND_COUNT);
}

void mspSequentialTestUpdate(MSP& msp)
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
                  (unsigned)(currentIndex + 1), (unsigned)test.cmd, test.name);
    advance();
  }
}

void mspSequentialTestHandleFrame(const MspFrame& frame)
{
  if (!running || !waiting || !frame.valid || frame.direction != '>') return;

  const TestCommand& test = commands[currentIndex];
  if (frame.cmd != test.cmd) return;

  ++okCount;
  printResponse(test, frame);
  advance();
}

bool mspSequentialTestIsRunning()
{
  return running;
}
