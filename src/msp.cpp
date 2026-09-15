/**
 * msp.cpp – MSP v1/v2 Parser und UART-Interface
 *
 * MspParser (public): feed, reset
 * MspParser (private): CRC, State-Machine
 * MSP (public): begin, update, sendV1/V2, Custom OSD
 * MSP (private): debugRaw, printFrame, crc8
 */

#include "msp.h"

// ============================================================================
// MspParser – Non-blocking State-Machine (MSP v1 + v2)
// ============================================================================

/** Konstruktor – Parser in IDLE. */
MspParser::MspParser() {
  reset();
}

/**
 * Reset the parser to its initial state.
 * Clears any partial frame data and returns the state machine to IDLE.
 * Useful after errors or when restarting communication.
 */
void MspParser::reset() {
  state = IDLE;  // Start waiting for a new frame header
  idx = 0;       // Payload write index
  frame = {};    // Clear the working frame structure
  checksum = 0;  // Reset running checksum
}

/**
 * CRC-8/DVB-S2 calculation (used by MSP v2).
 * Polynomial: 0xD5
 *
 * @param crc  Current CRC value
 * @param a    Next byte to process
 * @return     Updated CRC value
 */
uint8_t MspParser::crc8_dvb_s2(uint8_t crc, uint8_t a) {
  crc ^= a;
  for (int i = 0; i < 8; i++) {
    if (crc & 0x80)
      crc = (crc << 1) ^ 0xD5;  // XOR with polynomial if MSB is set
    else
      crc = (crc << 1);
  }
  return crc;
}

/**
 * Feed a single received byte into the state machine.
 * Returns true when a complete and valid frame has been assembled.
 *
 * @param b    Incoming byte from the serial port
 * @param out  Reference to the structure that will receive the finished frame
 * @return     true if a complete frame is ready, false otherwise
 */
bool MspParser::feed(uint8_t b, MspFrame& out) {
  switch (state) {

    // ----------------------------------------------------------------------
    // Waiting for the start of a new frame ('$')
    // ----------------------------------------------------------------------
    case IDLE:
      if (b == '$')
        state = HEADER_START;
      break;

    // ----------------------------------------------------------------------
    // After '$' we expect 'M' (v1) or 'X' (v2)
    // ----------------------------------------------------------------------
    case HEADER_START:
      if (b == 'M') {
        frame.isV2 = false;  // MSP v1 frame
        state = HEADER_M;
      } else if (b == 'X') {
        frame.isV2 = true;  // MSP v2 frame
        state = HEADER_M;
      } else {
        state = IDLE;  // Invalid header → restart
      }
      break;

    // ----------------------------------------------------------------------
    // Direction character: '<' = request (to FC), '>' = reply (from FC)
    // ----------------------------------------------------------------------
    case HEADER_M:
      if (b == '<' || b == '>') {
        frame.direction = b;
        state = HEADER_DIR;
      } else {
        state = IDLE;
      }
      break;

    // ----------------------------------------------------------------------
    // After direction:
    //   v1 → size byte
    //   v2 → flags byte (start CRC calculation)
    // ----------------------------------------------------------------------
    case HEADER_DIR:
      if (!frame.isV2) {
        // MSP v1: size is a single byte
        frame.size = b;
        checksum = b;
        state = HEADER_SIZE;
      } else {
        // MSP v2: flags, then cmd (u16 LE), then size (u16 LE)
        checksum = crc8_dvb_s2(0, b);
        state = HEADER_CMD;
      }
      break;

    // ----------------------------------------------------------------------
    // v1: command byte after size
    // v2: not used for size (v2 size is HEADER_SIZE_H path)
    // ----------------------------------------------------------------------
    case HEADER_SIZE:
      if (!frame.isV2) {
        frame.cmd = b;
        checksum ^= b;
        idx = 0;
        state = (frame.size > 0) ? PAYLOAD : CHECKSUM;
      } else {
        // should not reach for pure v2 path
        state = IDLE;
      }
      break;

    // ----------------------------------------------------------------------
    // MSP v2: cmd low / cmd high / size low / size high
    // ----------------------------------------------------------------------
    case HEADER_CMD:
      // cmd low
      frame.cmd = b;
      checksum = crc8_dvb_s2(checksum, b);
      state = HEADER_CMD_H;
      break;

    case HEADER_CMD_H:
      // cmd high
      frame.cmd |= (uint16_t)b << 8;
      checksum = crc8_dvb_s2(checksum, b);
      state = HEADER_SIZE_H;  // next byte = size low
      idx = 0;                // 0 = expect size low
      break;

    case HEADER_SIZE_H:
      if (idx == 0) {
        // size low
        frame.size = b;
        checksum = crc8_dvb_s2(checksum, b);
        idx = 1;
        // stay in HEADER_SIZE_H for size high
      } else {
        // size high
        frame.size |= (uint16_t)b << 8;
        checksum = crc8_dvb_s2(checksum, b);
        idx = 0;
        state = (frame.size > 0) ? PAYLOAD : CHECKSUM;
      }
      break;

    // ----------------------------------------------------------------------
    // Collect payload bytes and update checksum
    // ----------------------------------------------------------------------
    case PAYLOAD:
      if (idx < frame.size && idx < sizeof(frame.payload)) {
        frame.payload[idx++] = b;
        if (frame.isV2)
          checksum = crc8_dvb_s2(checksum, b);
        else
          checksum ^= b;  // MSP v1 uses simple XOR
      }
      // Move to checksum state when all payload bytes are received
      if (idx >= frame.size)
        state = CHECKSUM;
      break;

    // ----------------------------------------------------------------------
    // Final checksum byte – validate and finish the frame
    // ----------------------------------------------------------------------
    case CHECKSUM:
      frame.checksum = b;
      frame.valid = (b == checksum);  // Compare received vs calculated
      state = IDLE;                   // Ready for next frame
      out = frame;                    // Copy finished frame to caller
      return true;                    // Signal that a complete frame is ready
  }

  return false;  // Frame not yet complete
}


// ============================================================================
// MSP – High-level interface for sending / receiving MSP messages
// ============================================================================

/**
 * Constructor
 * Initializes member variables to safe defaults.
 */
MSP::MSP(bool debug)
  : port(nullptr), debugEnabled(debug), frameCb(nullptr) {}

/**
 * Initialize the MSP interface.
 * Configures the HardwareSerial port and resets the parser.
 *
 * @param serial  Reference to the HardwareSerial instance (e.g. Serial1)
 * @param rxPin   GPIO used for RX
 * @param txPin   GPIO used for TX
 * @param baud    Baud rate (normally 115200)
 */
void MSP::begin(HardwareSerial& serial, int8_t rxPin, int8_t txPin, uint32_t baud) {
  port = &serial;
  port->begin(baud, SERIAL_8N1, rxPin, txPin);
  parser.reset();
  Serial.printf("[MSP] UART started – RX=%d TX=%d %lu baud\n", rxPin, txPin, baud);
}

/**
 * Non-blocking update function – must be called regularly from loop().
 * Reads available bytes, optionally dumps them, feeds the parser,
 * and invokes the user callback when a complete frame arrives.
 */
void MSP::update() {
  if (!port) return;

  while (port->available()) {
    uint8_t b = port->read();

    // 1. Optional raw hex dump of the incoming stream
    if (rawDumpEnabled) {
      debugRaw(b);
    }

    // 2. Optional forwarding of raw bytes to USB Serial
    //    (useful for external monitoring tools)
    if (forwardRaw) {
      Serial.write(b);
    }

    // 3. Feed the byte into the state-machine parser
    if (parser.feed(b, last)) {
      // A complete frame is ready
      if (debugEnabled)
        printFrame(last);  // Human-readable debug output

      if (frameCb)
        frameCb(last);  // User-supplied callback
    }
  }
}

/**
 * Debug helper: print incoming bytes as a continuous hex dump.
 * Each line is prefixed with "<<" to indicate direction (FC → ESP).
 * 16 bytes per line for readability.
 */
void MSP::debugRaw(uint8_t b) {
  static char line[80];
  static uint8_t pos = 0;

  if (pos == 0) {
    strcpy(line, "<< ");  // Incoming stream prefix
  }

  sprintf(line + 3 + pos * 3, "%02X ", b);
  pos++;

  if (pos >= 16) {
    Serial.println(line);
    pos = 0;
  }
}

/**
 * Send an MSP v1 request / command.
 *
 * Frame format: $M< <size> <cmd> [payload...] <checksum>
 * Checksum = XOR of size + cmd + all payload bytes
 *
 * @param cmd      Command ID (0–255)
 * @param payload  Pointer to payload data (can be nullptr)
 * @param size     Payload length in bytes
 */
void MSP::sendV1(uint8_t cmd, const uint8_t* payload, uint8_t size) {
  if (!port) return;

  uint8_t checksum = size ^ cmd;

  port->write('$');
  port->write('M');
  port->write('<');  // Direction: request to FC
  port->write(size);
  port->write(cmd);

  for (uint8_t i = 0; i < size; i++) {
    port->write(payload[i]);
    checksum ^= payload[i];
  }
  port->write(checksum);
}

/**
 * Send an MSP v2 request / command.
 *
 * Frame format: $X< <flags> <sizeL> <sizeH> <cmdL> <cmdH> [payload...] <crc8>
 * CRC-8/DVB-S2 is calculated over flags + size + cmd + payload
 *
 * @param cmd      16-bit command ID
 * @param payload  Pointer to payload data (can be nullptr)
 * @param size     Payload length in bytes
 */
void MSP::sendV2(uint16_t cmd, const uint8_t* payload, uint16_t size) {
  if (!port) return;

  // MSP v2: $ X < flags cmdL cmdH sizeL sizeH payload crc8
  uint8_t checksum = 0;

  port->write('$');
  port->write('X');
  port->write('<');       // Direction: request to FC
  port->write(0);         // flags
  checksum = crc8(0, 0);

  // Command (little-endian) – vor der Size!
  port->write(cmd & 0xFF);
  checksum = crc8(checksum, cmd & 0xFF);
  port->write(cmd >> 8);
  checksum = crc8(checksum, cmd >> 8);

  // Size (little-endian)
  port->write(size & 0xFF);
  checksum = crc8(checksum, size & 0xFF);
  port->write(size >> 8);
  checksum = crc8(checksum, size >> 8);

  for (uint16_t i = 0; i < size; i++) {
    port->write(payload[i]);
    checksum = crc8(checksum, payload[i]);
  }
  port->write(checksum);
}

/**
 * Send a single Custom OSD message (MSP2_SET_TEXT).
 *
 * Payload layout:
 *   byte 0  : sub-ID (MSP2TEXT_CUSTOM_MSG_0 + index)
 *   byte 1..: text (max 16 characters, no null terminator required)
 *
 * @param index  Message slot (0 … CUSTOM_MSG_MAX_NUM-1)
 * @param text   Null-terminated C-string to display
 */
void MSP::sendCustomOsd(uint8_t index, const char* text) {
  if (index >= CUSTOM_MSG_MAX_NUM || !text) return;

  // Betaflight MSP2_SET_TEXT:
  //   [type][length][chars…]  type = MSP2TEXT_CUSTOM_MSG_0 + index
  uint8_t payload[18];
  uint8_t len = strlen(text);
  if (len > 16) len = 16;

  payload[0] = MSP2TEXT_CUSTOM_MSG_0 + index;
  payload[1] = len;
  memcpy(&payload[2], text, len);

  sendV2(MSP2_SET_TEXT, payload, (uint16_t)(len + 2));
}

/**
 * Convenience helper: send multiple Custom OSD messages at once.
 *
 * @param texts  Array of C-strings (can contain nullptr or empty strings)
 */
void MSP::sendCustomOsdAll(const char* texts[CUSTOM_MSG_MAX_NUM]) {
  for (uint8_t i = 0; i < CUSTOM_MSG_MAX_NUM; i++) {
    if (texts[i] && texts[i][0]) {
      sendCustomOsd(i, texts[i]);
    }
  }
}

/**
 * Human-readable debug printer for received frames.
 * Special handling for the two most useful commands:
 *   - MSP_STATUS (101) → Arm status, cycle time, CPU load
 *   - MSP_RC     (105) → All RC channels including AUX switches
 */


void MSP::printFrame(const MspFrame& f) {
  Serial.printf("\n[MSP %s] dir=%c  cmd=0x%04X (%u)  size=%u  %s\n",
                f.isV2 ? "v2" : "v1",
                f.direction,
                f.cmd, f.cmd,
                f.size,
                f.valid ? "OK" : "CRC-FAIL");

  // ------------------------------------------------------------------
  // MSP_STATUS (101)
  // ------------------------------------------------------------------
  if (f.cmd == 101 && f.size >= 11 && f.valid) {
    uint16_t cycleTime = f.payload[0] | (f.payload[1] << 8);
    uint32_t flags     = f.payload[6] |
                        (f.payload[7]  << 8)  |
                        (f.payload[8]  << 16) |
                        (f.payload[9]  << 24);
    uint8_t  load      = (f.size > 11) ? f.payload[11] : 0;
    bool     armed     = (flags & 0x01) != 0;

    Serial.printf("  → STATUS: %s | cycle=%u µs | load=%u%%\n",
                  armed ? "ARMED" : "DISARMED", cycleTime, load);
  }

  // ------------------------------------------------------------------
  // MSP_RC (105)
  // ------------------------------------------------------------------
  else if (f.cmd == 105 && f.size >= 8 && f.valid) {
    uint8_t channels = f.size / 2;
    Serial.printf("  → RC (%u channels):\n", channels);

    for (uint8_t i = 0; i < channels; i++) {
      uint16_t val = f.payload[i * 2] | (f.payload[i * 2 + 1] << 8);
      if (i < 4) {
        const char* name[] = {"Roll", "Pitch", "Yaw", "Throttle"};
        Serial.printf("     %s: %u\n", name[i], val);
      } else {
        Serial.printf("     AUX%u: %u", i - 3, val);
        if      (val < 1300) Serial.print(" [LOW]");
        else if (val > 1700) Serial.print(" [HIGH]");
        else                 Serial.print(" [MID]");
        Serial.println();
      }
    }
  }

  // ------------------------------------------------------------------
  // MSP_DISPLAYPORT (182)  ← NEW
  // ------------------------------------------------------------------
  else if (f.cmd == MSP_DISPLAYPORT && f.size >= 1 && f.valid) {
    uint8_t subcmd = f.payload[0];

    switch (subcmd) {
      case MSP_DP_HEARTBEAT:
        Serial.println("  → DP: HEARTBEAT");
        break;

      case MSP_DP_RELEASE:
        Serial.println("  → DP: RELEASE");
        break;

      case MSP_DP_CLEAR_SCREEN:
        Serial.println("  → DP: CLEAR_SCREEN");
        break;

      case MSP_DP_WRITE_STRING: {
        if (f.size < 5) {
          Serial.println("  → DP: WRITE_STRING (truncated)");
          break;
        }
        uint8_t row  = f.payload[1];
        uint8_t col  = f.payload[2];
        uint8_t attr = f.payload[3];

        // Extract null-terminated string
        char str[32] = {0};
        uint8_t len = f.size - 4;
        if (len > 30) len = 30;
        memcpy(str, &f.payload[4], len);

        bool blink = (attr & 0x40) != 0;
        uint8_t font = attr & 0x03;

        Serial.printf("  → DP: WRITE_STRING  row=%u  col=%u  font=%u%s  \"%s\"\n",
                      row, col, font,
                      blink ? " BLINK" : "",
                      str);
        break;
      }

      case MSP_DP_DRAW_SCREEN:
        Serial.println("  → DP: DRAW_SCREEN");
        break;

      case MSP_DP_OPTIONS:
        if (f.size >= 2) {
          Serial.printf("  → DP: OPTIONS  mode=%u\n", f.payload[1]);
        } else {
          Serial.println("  → DP: OPTIONS");
        }
        break;

      case MSP_DP_SYS:
        if (f.size >= 4) {
          Serial.printf("  → DP: SYS  row=%u  col=%u  element=%u\n",
                        f.payload[1], f.payload[2], f.payload[3]);
        } else {
          Serial.println("  → DP: SYS");
        }
        break;

      default:
        Serial.printf("  → DP: UNKNOWN subcmd=%u\n", subcmd);
        // fallback hex dump
        Serial.print("     payload: ");
        for (uint16_t i = 0; i < f.size; i++) {
          Serial.printf("%02X ", f.payload[i]);
        }
        Serial.println();
        break;
    }
  }

  // ------------------------------------------------------------------
  // Fallback for all other commands
  // ------------------------------------------------------------------
  else if (f.size > 0) {
    Serial.print("  payload: ");
    for (uint16_t i = 0; i < f.size; i++) {
      Serial.printf("%02X ", f.payload[i]);
    }
    Serial.println();
  }
}
/**
 * CRC-8/DVB-S2 helper used by sendV2().
 * Identical algorithm to the one inside MspParser.
 */
uint8_t MSP::crc8(uint8_t crc, uint8_t a) {
  crc ^= a;
  for (int i = 0; i < 8; i++) {
    if (crc & 0x80)
      crc = (crc << 1) ^ 0xD5;
    else
      crc = (crc << 1);
  }
  return crc;
}


// ---------------------------------------------------------------------------
// STATUS / RC helpers (Instanz-API)
// ---------------------------------------------------------------------------

bool MSP::isStatusFrame(const MspFrame& f) const {
  return f.valid && f.cmd == CMD_STATUS && f.size >= 7;
}

bool MSP::isArmed(const MspFrame& f) const {
  if (!isStatusFrame(f)) return false;
  uint32_t flags = f.payload[6];
  if (f.size >= 10) {
    flags = (uint32_t)f.payload[6]
          | ((uint32_t)f.payload[7] << 8)
          | ((uint32_t)f.payload[8] << 16)
          | ((uint32_t)f.payload[9] << 24);
  }
  return (flags & 0x01) != 0;
}

bool MSP::isRcFrame(const MspFrame& f) const {
  return f.valid && f.cmd == CMD_RC && f.size >= 2;
}

void MSP::setRcChannel(uint8_t channel) {
  rcChannelIndex_ = (channel > 15) ? MSP_RC_SHUTTER_CH : channel;
}

bool MSP::rcChannel(const MspFrame& f, uint16_t& value) const {
  if (!isRcFrame(f)) return false;
  const uint8_t channels = f.size / 2;
  if (rcChannelIndex_ >= channels) return false;
  const uint16_t off = (uint16_t)rcChannelIndex_ * 2;
  value = (uint16_t)f.payload[off] | ((uint16_t)f.payload[off + 1] << 8);
  return true;
}

// ---------------------------------------------------------------------------
// GoPro Settings Bridge → FC
// ---------------------------------------------------------------------------

void MSP::sendSetResult(uint8_t settingId, uint8_t status,
                        const uint8_t* value, uint8_t valueLen) {
  uint8_t pl[20];
  if (valueLen > 16) valueLen = 16;
  pl[0] = settingId;
  pl[1] = status;
  pl[2] = valueLen;
  if (value && valueLen) {
    memcpy(&pl[3], value, valueLen);
  }
  sendV2(MSP2_GP_SET_RESULT, pl, (uint16_t)(3 + valueLen));
}

void MSP::sendSettingsReport(uint8_t resolution, uint8_t fps) {
  uint8_t pl[16];
  uint8_t n = 0;
  pl[n++] = 2;  // count
  // Setting 2 Resolution
  pl[n++] = 0x02;
  pl[n++] = 1;
  pl[n++] = resolution;
  // Setting 3 FPS
  pl[n++] = 0x03;
  pl[n++] = 1;
  pl[n++] = fps;
  sendV2(MSP2_GP_SETTINGS_REPORT, pl, n);
}
