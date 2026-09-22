#include "MspSequentialQueryTest.h"

namespace
{

  struct TestCommand
  {
    uint8_t cmd;
    const char *name;
  };

  // IMPORTANT: Keep these lists intentionally duplicated.
  // Betaflight gets the complete read/query test set.
  // KISS gets its own conservative list containing only commands known to be useful/supported.
  static const TestCommand betaflightTests[] = {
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
                        {MSP_BLACKBOX_CONFIG, "MSP_BLACKBOX_CONFIG"},
                         {MSP_TRANSPONDER_CONFIG, "MSP_TRANSPONDER_CONFIG"}, 
                         {MSP_OSD_CONFIG, "MSP_OSD_CONFIG"},
                          {MSP_VTX_CONFIG, "MSP_VTX_CONFIG"},
                           {MSP_ADVANCED_CONFIG, "MSP_ADVANCED_CONFIG"},
                            {MSP_PID_ADVANCED, "MSP_PID_ADVANCED"},
                             {MSP_CAMERA_CONTROL, "MSP_CAMERA_CONTROL"},
                              {MSP_STATUS, "MSP_STATUS"}, 
                             {MSP_VTX_CONFIG, "MSP_VTX_CONFIG"},
                              {MSP_STATUS_EX, "MSP_STATUS_EX"},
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
                                 {MSP_BOXIDS, "MSP_BOXIDS"},
                                  {MSP_SERVO_CONFIGURATIONS, "MSP_SERVO_CONFIGURATIONS"},
                                  {MSP_MOTOR_3D_CONFIG, "MSP_MOTOR_3D_CONFIG"},
                                  {MSP_RC_DEADBAND, "MSP_RC_DEADBAND"},
                                   {MSP_SENSOR_ALIGNMENT, "MSP_SENSOR_ALIGNMENT"}, 
                                  {MSP_VOLTAGE_METERS, "MSP_VOLTAGE_METERS"},
                                   {MSP_CURRENT_METERS, "MSP_CURRENT_METERS"},
                                    {MSP_BATTERY_STATE, "MSP_BATTERY_STATE"},
                                     {MSP_MOTOR_CONFIG, "MSP_MOTOR_CONFIG"},
                                      {MSP_GPS_CONFIG, "MSP_GPS_CONFIG"},
                                       {MSP_COMPASS_CONFIG, "MSP_COMPASS_CONFIG"}, 
                                       {MSP_ESC_SENSOR_DATA, "MSP_ESC_SENSOR_DATA"}, 
                                       {MSP_GPS_RESCUE, "MSP_GPS_RESCUE"},
                                        {MSP_GPS_RESCUE_PIDS, "MSP_GPS_RESCUE_PIDS"}, 
                                        {MSP_SIMPLIFIED_TUNING, "MSP_SIMPLIFIED_TUNING"},
                                         {MSP_CALCULATE_SIMPLIFIED_PID, "MSP_CALCULATE_SIMPLIFIED_PID"},
                                          {MSP_CALCULATE_SIMPLIFIED_GYRO, "MSP_CALCULATE_SIMPLIFIED_GYRO"},
                                           {MSP_CALCULATE_SIMPLIFIED_DTERM, "MSP_CALCULATE_SIMPLIFIED_DTERM"}, 
                               {MSP_VALIDATE_SIMPLIFIED_TUNING, "MSP_VALIDATE_SIMPLIFIED_TUNING"},
                                {MSP_STATUS_EX, "MSP_STATUS_EX"},
                                {MSP_UID, "MSP_UID"},
                                 {MSP_GPSSVINFO, "MSP_GPSSVINFO"},
                                 {MSP_ATTITUDE_QUATERNION, "MSP_ATTITUDE_QUATERNION"},
                                  {MSP_OSD_VIDEO_CONFIG, "MSP_OSD_VIDEO_CONFIG"},
                                  {MSP_DISPLAYPORT, "MSP_DISPLAYPORT"},
                                   {MSP_MODE_RANGES_EXTRA, "MSP_MODE_RANGES_EXTRA"}};

  // Deliberately duplicated instead of deriving/filtering from betaflightTests.
  // Commands that previously produced timeouts on KISS are not included here.
  static const TestCommand kissTests[] = {
      {MSP_API_VERSION, "MSP_API_VERSION"},
      {MSP_FC_VARIANT, "MSP_FC_VARIANT"},
      {MSP_FC_VERSION, "MSP_FC_VERSION"},
      {MSP_BOARD_INFO, "MSP_BOARD_INFO"},
      {MSP_BUILD_INFO, "MSP_BUILD_INFO"},
      {MSP_NAME, "MSP_NAME"},
      {MSP_STATUS, "MSP_STATUS"},
      {MSP_MOTOR, "MSP_MOTOR"},
      {MSP_RC, "MSP_RC"},
      {MSP_ALTITUDE, "MSP_ALTITUDE"},
      {MSP_ANALOG, "MSP_ANALOG"},
      {MSP_RC_TUNING, "MSP_RC_TUNING"},
      {MSP_PID, "MSP_PID"},
      {MSP_SERVO_CONFIGURATIONS, "MSP_SERVO_CONFIGURATIONS"},
      {MSP_VOLTAGE_METERS, "MSP_VOLTAGE_METERS"},
      {MSP_DISPLAYPORT, "MSP_DISPLAYPORT"}};

  constexpr size_t BETAFIGHT_COUNT = sizeof(betaflightTests) / sizeof(betaflightTests[0]);
  constexpr size_t KISS_COUNT = sizeof(kissTests) / sizeof(kissTests[0]);
  constexpr uint32_t RESPONSE_TIMEOUT_MS = 500;
  constexpr uint32_t NEXT_COMMAND_DELAY_MS = 50;

  MSP *testMsp = nullptr;
  const TestCommand *activeTests = nullptr;
  size_t activeCount = 0;
  MspTestCase activeTestCase = MspTestCase::Betaflight;
  size_t currentIndex = 0;
  uint32_t commandStartedAt = 0;
  uint32_t nextCommandAt = 0;
  bool waiting = false;
  bool running = false;
  uint16_t okCount = 0;
  uint16_t timeoutCount = 0;

  uint16_t readU16(const uint8_t *p)
  {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
  }

  int16_t readS16(const uint8_t *p)
  {
    return (int16_t)readU16(p);
  }

  uint32_t readU32(const uint8_t *p)
  {
    return (uint32_t)p[0] |
           ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
  }

  void printPayloadHex(const MspFrame &frame)
  {
    Serial.print("   PAYLOAD: ");
    for (uint16_t i = 0; i < frame.size; ++i)
    {
      Serial.printf("%02X", frame.payload[i]);
      if (i + 1 < frame.size)
        Serial.print(' ');
    }
    Serial.println();
  }

  void printPayloadAscii(const MspFrame &frame)
  {
    if (frame.size == 0)
      return;

    bool printable = true;
    for (uint16_t i = 0; i < frame.size; ++i)
    {
      const uint8_t c = frame.payload[i];
      if (c != 0 && (c < 32 || c > 126))
      {
        printable = false;
        break;
      }
    }
    if (!printable)
      return;

    Serial.print("   ASCII:   ");
    Serial.print('"');
    for (uint16_t i = 0; i < frame.size; ++i)
    {
      const char c = (char)frame.payload[i];
      if (c == 0)
        break;
      Serial.print(c);
    }
    Serial.println('"');
  }

  void decodeKnownPayload(const TestCommand &test, const MspFrame &frame)
  {
    const uint8_t *p = frame.payload;
    const uint16_t n = frame.size;

    switch (test.cmd)
    {
    case MSP_API_VERSION:
      if (n >= 3)
        Serial.printf("   API:      protocol=%u version=%u.%u\n", p[0], p[1], p[2]);
      break;
    case MSP_FC_VARIANT:
    case MSP_NAME:
    case MSP_BOXNAMES:
    case MSP_PIDNAMES:
      printPayloadAscii(frame);
      break;
    case MSP_FC_VERSION:
      if (n >= 3)
        Serial.printf("   FC:       version=%u.%u.%u\n", p[0], p[1], p[2]);
      break;
    case MSP_RX_MAP:
      if (n >= 16)
      {
        Serial.print("   RX MAP:   ");
        for (uint8_t i = 0; i < 16; ++i)
        {
          if (i)
            Serial.print(' ');
          Serial.printf("%u", p[i]);
        }
        Serial.println();
      }
      break;
    case MSP_OSD_CONFIG:
      if (n >= 12)
      {
        Serial.printf("   UID:      %02X%02X%02X%02X-%02X%02X%02X%02X-%02X%02X%02X%02X\n",
                      p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11]);
      }
      break;
    case MSP_STATUS:
      if (n >= 11)
      {
        const uint16_t cycleTime = readU16(&p[0]);
        const uint16_t i2cErrors = readU16(&p[2]);
        const uint16_t sensors = readU16(&p[4]);
        const uint32_t flags = readU32(&p[6]);
        const uint8_t profile = p[10];
        const uint8_t userFlags = (uint8_t)((flags >> 24) & 0x0F);
        Serial.printf("   STATUS:   cycle=%u i2c=%u sensors=0x%04X flags=0x%08lX profile=%u\n",
                      cycleTime, i2cErrors, sensors, (unsigned)flags, profile);
        Serial.printf("   USER:     USER1=%s USER2=%s USER3=%s USER4=%s\n",
                      (userFlags & 0x01) ? "ON" : "OFF", (userFlags & 0x02) ? "ON" : "OFF",
                      (userFlags & 0x04) ? "ON" : "OFF", (userFlags & 0x08) ? "ON" : "OFF");
      }
      break;
    case MSP_RC:
      if (n >= 2)
      {
        Serial.print("   RC:       ");
        for (uint8_t i = 0; i < n / 2; ++i)
        {
          if (i)
            Serial.print(' ');
          Serial.printf("CH%u=%u", i + 1, readU16(&p[i * 2]));
        }
        Serial.println();
      }
      break;
    case MSP_ATTITUDE:
      if (n >= 6)
        Serial.printf("   ATTITUDE: roll=%d pitch=%d yaw=%d\n", readS16(&p[0]), readS16(&p[2]), readS16(&p[4]));
      break;
    case MSP_ALTITUDE:
      if (n >= 4)
        Serial.printf("   ALTITUDE: altitude=%ld vario=%d\n", (long)readU32(&p[0]), n >= 6 ? readS16(&p[4]) : 0);
      break;
    case MSP_ANALOG:
      if (n >= 7)
        Serial.printf("   ANALOG:   voltage=%u battery=%u rssi=%u current=%d capacity=%u\n",
                      p[0], p[1], p[2], readS16(&p[3]), readU16(&p[5]));
      break;
    case MSP_WP:
      if (n)
      {
        Serial.print("   BOX IDS:  ");
        for (uint16_t i = 0; i < n; ++i)
        {
          if (i)
            Serial.print(' ');
          Serial.printf("%u", p[i]);
        }
        Serial.println();
      }
      break;
    case MSP_DISPLAYPORT:
      if (n)
        Serial.printf("   DISPLAYPORT: subcmd=%u\n", p[0]);
      break;
    default:
      break;
    }
  }

  void printResponse(const TestCommand &test, const MspFrame &frame)
  {
    Serial.printf("[MSP TEST] #%u CMD=%u %s <- RX OK len=%u\n",
                  (unsigned)(currentIndex + 1), test.cmd, test.name, frame.size);
    printPayloadHex(frame);
    printPayloadAscii(frame);
    decodeKnownPayload(test, frame);
  }

  void sendCurrent()
  {
    const TestCommand &test = activeTests[currentIndex];
    Serial.printf("[MSP TEST] #%u/%u CMD=%u %s -> TX\n",
                  (unsigned)(currentIndex + 1), (unsigned)activeCount, test.cmd, test.name);
    testMsp->requestV1(test.cmd);
    commandStartedAt = millis();
    waiting = true;
  }

  void advance()
  {
    ++currentIndex;
    waiting = false;
    if (currentIndex >= activeCount)
    {
      running = false;
      Serial.printf("[MSP TEST] DONE case=%s OK=%u TIMEOUT=%u TOTAL=%u\n",
                    activeTestCase == MspTestCase::Betaflight ? "Betaflight" : "KISS",
                    okCount, timeoutCount, (unsigned)activeCount);
      return;
    }
    nextCommandAt = millis() + NEXT_COMMAND_DELAY_MS;
  }

} // namespace

void mspSequentialTestStart(MSP &msp, MspTestCase testCase)
{
  testMsp = &msp;
  activeTestCase = testCase;
  activeTests = testCase == MspTestCase::Betaflight ? betaflightTests : kissTests;
  activeCount = testCase == MspTestCase::Betaflight ? BETAFIGHT_COUNT : KISS_COUNT;
  currentIndex = 0;
  commandStartedAt = 0;
  nextCommandAt = millis();
  waiting = false;
  running = true;
  okCount = 0;
  timeoutCount = 0;

  Serial.printf("[MSP TEST] START case=%s - %u read/query commands\n",
                activeTestCase == MspTestCase::Betaflight ? "Betaflight" : "KISS",
                (unsigned)activeCount);
}

void mspSequentialTestUpdate(MSP &msp)
{
  if (!running)
    return;

  if (!waiting)
  {
    if ((int32_t)(millis() - nextCommandAt) >= 0)
      sendCurrent();
    return;
  }

  if (millis() - commandStartedAt >= RESPONSE_TIMEOUT_MS)
  {
    const TestCommand &test = activeTests[currentIndex];
    Serial.printf("[MSP TEST] #%u CMD=%u %s -> TIMEOUT\n",
                  (unsigned)(currentIndex + 1), test.cmd, test.name);
    ++timeoutCount;
    advance();
  }
}

void mspSequentialTestHandleFrame(const MspFrame &frame)
{
  if (!running || !waiting)
    return;
  if (!frame.valid)
    return;

  const TestCommand &test = activeTests[currentIndex];
  if (frame.cmd != test.cmd)
    return;

  ++okCount;
  printResponse(test, frame);
  advance();
}

bool mspSequentialTestIsRunning()
{
  return running;
}
