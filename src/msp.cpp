#include "msp.h"
#include "SerialDebug.h"

// Setzt den Parser beim Erzeugen auf den Zustand zum Suchen nach einem Frame.
MspParser::MspParser() { reset(); }

// Verwirft einen unvollständigen Frame und initialisiert Prüfsumme und Zustand neu.
void MspParser::reset() {
  state = IDLE;
  idx = 0;
  frame = {};
  checksum = 0;
}

// Berechnet einen Schritt der DVB-S2-CRC für MSP-v2-Frames.
uint8_t MspParser::crc8_dvb_s2(uint8_t crc, uint8_t a) {
  crc ^= a;
  for (int i = 0; i < 8; i++)
    crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0xD5) : (uint8_t)(crc << 1);
  return crc;
}

// Nimmt ein Byte entgegen und gibt true zurück, sobald ein vollständiger Frame vorliegt.
bool MspParser::feed(uint8_t b, MspFrame& out) {
  switch (state) {
    case IDLE:
      if (b == '$') state = HEADER_START;
      break;
    case HEADER_START:
      if (b == 'M') { frame.isV2 = false; state = HEADER_M; }
      else if (b == 'X') { frame.isV2 = true; state = HEADER_M; }
      else state = IDLE;
      break;
    case HEADER_M:
      if (b == '<' || b == '>') { frame.direction = b; state = HEADER_DIR; }
      else state = IDLE;
      break;
    case HEADER_DIR:
      if (!frame.isV2) {
        frame.size = b;
        checksum = b;
        state = HEADER_SIZE;
      } else {
        checksum = crc8_dvb_s2(0, b);
        state = HEADER_CMD;
      }
      break;
    case HEADER_SIZE:
      frame.cmd = b;
      checksum ^= b;
      idx = 0;
      state = (frame.size > 0) ? PAYLOAD : CHECKSUM;
      break;
    case HEADER_CMD:
      frame.cmd = b;
      checksum = crc8_dvb_s2(checksum, b);
      state = HEADER_CMD_H;
      break;
    case HEADER_CMD_H:
      frame.cmd |= (uint16_t)b << 8;
      checksum = crc8_dvb_s2(checksum, b);
      idx = 0;
      state = HEADER_SIZE_H;
      break;
    case HEADER_SIZE_H:
      if (idx == 0) {
        frame.size = b;
        checksum = crc8_dvb_s2(checksum, b);
        idx = 1;
      } else {
        frame.size |= (uint16_t)b << 8;
        checksum = crc8_dvb_s2(checksum, b);
        idx = 0;
        state = (frame.size > 0) ? PAYLOAD : CHECKSUM;
      }
      break;
    case PAYLOAD:
      if (idx < frame.size) {
        if (idx < sizeof(frame.payload))
          frame.payload[idx] = b;
        idx++;
        checksum = frame.isV2 ? crc8_dvb_s2(checksum, b) : (uint8_t)(checksum ^ b);
      }
      if (idx >= frame.size) state = CHECKSUM;
      break;
    case CHECKSUM:
      frame.checksum = b;
      frame.valid = (b == checksum);
      state = IDLE;
      out = frame;
      return true;
  }
  return false;
}

// Bindet den MSP-Zugriff an Einstellungen und übernimmt den Debug-Startzustand.
MSP::MSP(AppSettings& settings, bool debug)
  : settings_(settings), port(nullptr), debugEnabled(debug), frameCb(nullptr) {}

// Lädt persistierte USER-Modus-Bereiche in den flüchtigen Laufzeitzustand.
void MSP::loadSettings() {
  for (uint8_t i = 0; i < USER_MODE_COUNT; i++) {
    uint8_t aux = 0, start = 0, end = 0;
    if (settings_.getUserModeOverride(i, aux, start, end)) {
      setUserModeRange(i, {aux, start, end});
      userModeRangeOverride_[i] = true;
      SerialDebug.printf("[MSP] USER%u override loaded: AUX%u step=%u..%u\n", i + 1, aux + 1, start, end);
    }
  }
}

// Initialisiert UART und setzt Parser, RC-Cache sowie USER-Bereiche zurück.
void MSP::begin(HardwareSerial& serial, int8_t rxPin, int8_t txPin, uint32_t baud) {
  port = &serial;
  port->begin(baud, SERIAL_8N1, rxPin, txPin);
  parser.reset();
  rcChannelCount_ = 0;
  rcValuesValid_ = false;
  modeRangesReceived_ = false;
  for (uint8_t i = 0; i < USER_MODE_COUNT; i++) {
    userModeRanges_[i] = {};
    userModeRangeValid_[i] = false;
    userModeRangeOverride_[i] = false;
  }
  loadSettings();
  SerialDebug.printf("[MSP] UART started – RX=%d TX=%d %lu baud\n", rxPin, txPin, baud);
}

// Liest verfügbare UART-Bytes, aktualisiert Caches und ruft den Frame-Callback auf.
void MSP::update() {
  if (!port) return;

  while (port->available()) {
    uint8_t b = port->read();

    if (parser.feed(b, last)) {
      if (last.valid) {
        if (last.cmd == MSP_RC)
          cacheRc(last);
        else if (last.cmd == MSP_MODE_RANGES)
          parseModeRanges(last);
      }

      if (debugEnabled) printFrame(last);
      if (frameCb) frameCb(last);
    }
  }
}

// Sammelt rohe Eingabebytes und gibt jeweils 16 davon als Hex-Zeile aus.
void MSP::debugRaw(uint8_t b) {
  static char line[80];
  static uint8_t pos = 0;

  if (pos == 0) strcpy(line, "<< ");
  sprintf(line + 3 + pos * 3, "%02X ", b);
  pos++;

  if (pos >= 16) {
    SerialDebug.printf("%s\n", line);
    pos = 0;
  }
}

// Serialisiert und sendet einen MSP-v1-Frame mit Richtung und XOR-Prüfsumme.
void MSP::messageV1(uint8_t cmd, const uint8_t* payload, uint8_t size, char direction) {
  if (!port) return;

  uint8_t checksum = size ^ cmd;

  port->write('$');
  port->write('M');
  port->write(direction);
  port->write(size);
  port->write(cmd);

  for (uint8_t i = 0; i < size; i++) {
    const uint8_t value = payload ? payload[i] : 0;
    port->write(value);
    checksum ^= value;
  }

  port->write(checksum);
}

// Sendet einen MSP-v1-Request an den Flight Controller.
void MSP::requestV1(uint8_t cmd, const uint8_t* payload, uint8_t size) {
  messageV1(cmd, payload, size, '<');
}

// Sendet eine MSP-v1-Antwort in Richtung des verbundenen Gegenübers.
void MSP::responseV1(uint8_t cmd, const uint8_t* payload, uint8_t size) {
  messageV1(cmd, payload, size, '>');
}

// Serialisiert und sendet einen MSP-v2-Frame mit DVB-S2-Prüfsumme.
void MSP::messageV2(uint16_t cmd, const uint8_t* payload, uint16_t size, char direction) {
  if (!port) return;

  uint8_t checksum = 0;
  port->write('$');
  port->write('X');
  port->write(direction);
  port->write(0);
  checksum = crc8(0, 0);

  port->write(cmd & 0xFF);
  checksum = crc8(checksum, cmd & 0xFF);
  port->write(cmd >> 8);
  checksum = crc8(checksum, cmd >> 8);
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

// Sendet einen MSP-v2-Request an den Flight Controller.
void MSP::requestV2(uint16_t cmd, const uint8_t* payload, uint16_t size) {
  messageV2(cmd, payload, size, '<');
}

// Sendet eine MSP-v2-Antwort in Richtung des verbundenen Gegenübers.
void MSP::responseV2(uint16_t cmd, const uint8_t* payload, uint16_t size) {
  messageV2(cmd, payload, size, '>');
}

// Sendet einen begrenzten DisplayPort-Text für eine Zeile und Spalte.
void MSP::sendDisplayPortWrite(uint8_t row, uint8_t col, uint8_t attribute, const char* text) {
  if (!text) return;

  constexpr uint8_t MAX_TEXT_LEN = 30;
  uint8_t len = strlen(text);
  if (len > MAX_TEXT_LEN) len = MAX_TEXT_LEN;

  uint8_t payload[MAX_TEXT_LEN + 4];
  payload[0] = MSP_DP_WRITE_STRING;
  payload[1] = row;
  payload[2] = col;
  payload[3] = attribute;
  memcpy(&payload[4], text, len);

  responseV1(MSP_DISPLAYPORT, payload, (uint8_t)(len + 4));
}

// Sendet den DisplayPort-Befehl zum Zeichnen der vorbereiteten Anzeige.
void MSP::sendDisplayPortDraw() {
  const uint8_t payload[] = { MSP_DP_DRAW_SCREEN };
  responseV1(MSP_DISPLAYPORT, payload, sizeof(payload));
}

// Aktualisiert eine benutzerdefinierte OSD-Zeile über MSP-v2.
void MSP::sendCustomOsd(uint8_t index, const char* text) {
  if (index >= CUSTOM_MSG_MAX_NUM || !text) return;

  uint8_t payload[18];
  uint8_t len = strlen(text);
  if (len > 16) len = 16;
  payload[0] = MSP2TEXT_CUSTOM_MSG_0 + index;
  payload[1] = len;
  memcpy(&payload[2], text, len);
  requestV2(MSP2_SET_TEXT, payload, (uint16_t)(len + 2));
}

// Sendet alle nichtleeren benutzerdefinierten OSD-Zeilen.
void MSP::sendCustomOsdAll(const char* texts[CUSTOM_MSG_MAX_NUM]) {
  for (uint8_t i = 0; i < CUSTOM_MSG_MAX_NUM; i++)
    if (texts[i] && texts[i][0]) sendCustomOsd(i, texts[i]);
}

// Gibt Frame-Metadaten und bekannte Status-, RC- oder DisplayPort-Payloads aus.
void MSP::printFrame(const MspFrame& f) {
  SerialDebug.printf("\n[MSP %s] dir=%c  cmd=0x%04X (%u)  size=%u  %s\n",
                f.isV2 ? "v2" : "v1", f.direction,
                f.cmd, f.cmd, f.size, f.valid ? "OK" : "CRC-FAIL");

  if (f.cmd == MSP_STATUS && f.size >= 7 && f.valid) {
    uint16_t cycleTime = f.payload[0] | ((uint16_t)f.payload[1] << 8);
    uint32_t flags = f.payload[6];
    if (f.size >= 10) {
      flags = (uint32_t)f.payload[6]
            | ((uint32_t)f.payload[7] << 8)
            | ((uint32_t)f.payload[8] << 16)
            | ((uint32_t)f.payload[9] << 24);
    }
    uint8_t load = (f.size > 11) ? f.payload[11] : 0;
    SerialDebug.printf("  → STATUS: %s | cycle=%u µs | load=%u%%\n",
                  (flags & 0x01) ? "ARMED" : "DISARMED", cycleTime, load);
  }
  else if (f.cmd == MSP_RC && f.size >= 2 && f.valid) {
    uint8_t channels = f.size / 2;
    SerialDebug.printf("  → RC (%u channels):\n", channels);
    for (uint8_t i = 0; i < channels; i++) {
      uint16_t val = f.payload[i * 2] | ((uint16_t)f.payload[i * 2 + 1] << 8);
      if (i < 4) {
        const char* name[] = {"Roll", "Pitch", "Yaw", "Throttle"};
        SerialDebug.printf("     %s: %u\n", name[i], val);
      } else {
        const char* state = val < 1300 ? "LOW" : val > 1700 ? "HIGH" : "MID";
        SerialDebug.printf("     AUX%u: %u [%s]\n", i - 3, val, state);
      }
    }

    for (uint8_t i = 0; i < USER_MODE_COUNT; i++) {
      if (userModeRangeValid_[i]) {
        SerialDebug.printf("     USER%u: AUX%u %s\n",
                      i + 1,
                      userModeRanges_[i].auxChannel + 1,
                      isUserModeActive(i) ? "ON" : "OFF");
      }
    }
  }
  else if (f.cmd == MSP_MODE_RANGES && f.valid) {
    for (uint8_t i = 0; i < USER_MODE_COUNT; i++) {
      if (userModeRangeValid_[i]) {
        const ModeRange& r = userModeRanges_[i];
        SerialDebug.printf("  → USER%u: AUX%u  step=%u..%u\n",
                      i + 1, r.auxChannel + 1, r.startStep, r.endStep);
      }
    }
  }
  else if (f.cmd == MSP_DISPLAYPORT && f.size >= 1 && f.valid) {
    uint8_t subcmd = f.payload[0];
    switch (subcmd) {
      case MSP_DP_HEARTBEAT: SerialDebug.printf("  → DP: HEARTBEAT\n"); break;
      case MSP_DP_RELEASE: SerialDebug.printf("  → DP: RELEASE\n"); break;
      case MSP_DP_CLEAR_SCREEN: SerialDebug.printf("  → DP: CLEAR_SCREEN\n"); break;
      case MSP_DP_WRITE_STRING: {
        if (f.size < 5) { SerialDebug.printf("  → DP: WRITE_STRING (truncated)\n"); break; }
        uint8_t row = f.payload[1];
        uint8_t col = f.payload[2];
        uint8_t attr = f.payload[3];
        char str[32] = {0};
        uint8_t len = f.size - 4;
        if (len > 30) len = 30;
        memcpy(str, &f.payload[4], len);
        bool blink = (attr & 0x40) != 0;
        uint8_t font = attr & 0x03;
        SerialDebug.printf("  → DP: WRITE_STRING  row=%u  col=%u  font=%u%s  \"%s\"\n",
                      row, col, font, blink ? " BLINK" : "", str);
        break;
      }
      case MSP_DP_DRAW_SCREEN: SerialDebug.printf("  → DP: DRAW_SCREEN\n"); break;
      case MSP_DP_OPTIONS:
        if (f.size >= 2) SerialDebug.printf("  → DP: OPTIONS  mode=%u\n", f.payload[1]);
        else SerialDebug.printf("  → DP: OPTIONS\n");
        break;
      case MSP_DP_SYS:
        if (f.size >= 4)
          SerialDebug.printf("  → DP: SYS  row=%u  col=%u  element=%u\n",
                        f.payload[1], f.payload[2], f.payload[3]);
        else SerialDebug.printf("  → DP: SYS\n");
        break;
      default: SerialDebug.printf("  → DP: UNKNOWN subcmd=%u\n", subcmd); break;
    }
  }
  else if (f.size > 0) {
    SerialDebug.printf("  payload:");
    for (uint16_t i = 0; i < f.size && i < sizeof(f.payload); i++)
      SerialDebug.printf(" %02X", f.payload[i]);
    SerialDebug.printf("\n");
  }
}

// Aktualisiert die DVB-S2-CRC mit einem Byte.
uint8_t MSP::crc8(uint8_t crc, uint8_t a) {
  crc ^= a;
  for (int i = 0; i < 8; i++)
    crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0xD5) : (uint8_t)(crc << 1);
  return crc;
}

// Prüft Gültigkeit, MSP_STATUS-Kennung und Mindestlänge des Frames.
bool MSP::isStatusFrame(const MspFrame& f) const {
  return f.valid && f.cmd == MSP_STATUS && f.size >= 7;
}

// Liest das ARM-Flag aus einem gültigen MSP_STATUS-Frame.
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

// Prüft, ob der Frame gültige RC-Kanalwerte enthält.
bool MSP::isRcFrame(const MspFrame& f) const {
  return f.valid && f.cmd == MSP_RC && f.size >= 2;
}

// Übernimmt RC-Werte aus einem extern geparsten Frame in den internen Cache.
void MSP::applyRcFrame(const MspFrame& f) {
  cacheRc(f);
}

// Liest den für USER1 konfigurierten AUX-Wert direkt aus einem RC-Frame.
bool MSP::rcChannel(const MspFrame& f, uint16_t& value) const {
  if (!isRcFrame(f)) return false;
  if (!userModeRangeValid_[0]) return false;

  const uint8_t rcIndex = 4 + userModeRanges_[0].auxChannel;
  const uint8_t channels = f.size / 2;
  if (rcIndex >= channels || rcIndex >= MAX_RC_CHANNELS) return false;

  const uint16_t off = (uint16_t)rcIndex * 2;
  value = (uint16_t)f.payload[off] | ((uint16_t)f.payload[off + 1] << 8);
  return true;
}

// Fragt die USER-Modusbereiche nur an, wenn noch keine Antwort vorliegt.
void MSP::requestModeRanges() {
  if (!modeRangesReceived_)
    requestV1((uint8_t)MSP_MODE_RANGES);
}

// Setzt einen gültigen USER-Bereich im Arbeitsspeicher, ohne ihn zu persistieren.
void MSP::setUserModeRange(uint8_t userIndex, const ModeRange& range) {
  if (userIndex >= USER_MODE_COUNT)
    return;
  if (range.auxChannel >= (MAX_RC_CHANNELS - 4))
    return;
  if (range.startStep > 48 || range.endStep > 48 || range.startStep > range.endStep)
    return;

  userModeRanges_[userIndex] = range;
  userModeRangeValid_[userIndex] = true;
}

// Setzt eine gültige USER-Bereichsüberschreibung und speichert sie im NVS.
void MSP::setUserModeOverride(uint8_t userIndex, const ModeRange& range) {
  if (userIndex >= USER_MODE_COUNT)
    return;
  if (range.auxChannel >= (MAX_RC_CHANNELS - 4))
    return;
  if (range.startStep > 48 || range.endStep > 48 || range.startStep > range.endStep)
    return;

  setUserModeRange(userIndex, range);
  userModeRangeOverride_[userIndex] = true;
  settings_.setUserModeOverride(userIndex, range.auxChannel, range.startStep, range.endStep);
}

// Entfernt eine USER-Bereichsüberschreibung und fordert FC-Werte erneut an.
void MSP::clearUserModeOverride(uint8_t userIndex) {
  if (userIndex >= USER_MODE_COUNT)
    return;

  settings_.clearUserModeOverride(userIndex);
  userModeRangeOverride_[userIndex] = false;
  userModeRangeValid_[userIndex] = false;
  userModeRanges_[userIndex] = {};
  modeRangesReceived_ = false;
  requestModeRanges();
}

// Dekodiert USER-Modusbereiche und lässt gespeicherte Überschreibungen unverändert.
void MSP::parseModeRanges(const MspFrame& f) {
  if (!f.valid || f.cmd != MSP_MODE_RANGES)
    return;

  modeRangesReceived_ = true;
  if (f.size < 4)
    return;

  const uint16_t count = f.size / 4;

  for (uint16_t i = 0; i < count; i++) {
    const uint16_t off = i * 4;
    const uint8_t modeId = f.payload[off + 0];

    uint8_t userIndex = 0xFF;
    if (modeId == MODE_USER1) userIndex = 0;
    else if (modeId == MODE_USER2) userIndex = 1;
    else if (modeId == MODE_USER3) userIndex = 2;
    else if (modeId == MODE_USER4) userIndex = 3;

    if (userIndex == 0xFF || userModeRangeOverride_[userIndex])
      continue;

    ModeRange& range = userModeRanges_[userIndex];
    range.auxChannel = f.payload[off + 1];
    range.startStep = f.payload[off + 2];
    range.endStep = f.payload[off + 3];
    userModeRangeValid_[userIndex] =
        range.auxChannel < (MAX_RC_CHANNELS - 4) &&
        range.startStep <= range.endStep &&
        range.endStep <= 48;
  }
}

// Liefert den gültigen USER-Bereich oder eine statische leere Ersatzreferenz.
const MSP::ModeRange& MSP::userModeRange(uint8_t userIndex) const {
  static const ModeRange invalidRange = {};
  if (userIndex >= USER_MODE_COUNT || !userModeRangeValid_[userIndex])
    return invalidRange;
  return userModeRanges_[userIndex];
}

// Kopiert gültige RC-Kanäle in den begrenzten internen Cache.
void MSP::cacheRc(const MspFrame& f) {
  if (!isRcFrame(f)) return;

  uint8_t count = f.size / 2;
  if (count > MAX_RC_CHANNELS) count = MAX_RC_CHANNELS;

  for (uint8_t i = 0; i < count; i++) {
    const uint16_t off = (uint16_t)i * 2;
    rcValues_[i] = (uint16_t)f.payload[off]
                 | ((uint16_t)f.payload[off + 1] << 8);
  }

  rcChannelCount_ = count;
  rcValuesValid_ = true;
}

// Liest einen AUX-Kanal aus dem zuletzt gespeicherten RC-Frame.
bool MSP::auxChannel(uint8_t auxIndex, uint16_t& value) const {
  if (!rcValuesValid_ || auxIndex >= (MAX_RC_CHANNELS - 4))
    return false;

  const uint8_t rcIndex = 4 + auxIndex;
  if (rcIndex >= rcChannelCount_)
    return false;

  value = rcValues_[rcIndex];
  return true;
}

// Prüft, ob der gecachte AUX-Wert innerhalb des angegebenen USER-Bereichs liegt.
bool MSP::isUserModeActive(uint8_t userIndex) const {
  if (userIndex >= USER_MODE_COUNT || !userModeRangeValid_[userIndex] || !rcValuesValid_)
    return false;

  const ModeRange& range = userModeRanges_[userIndex];
  uint16_t rcValue = 0;
  if (!auxChannel(range.auxChannel, rcValue))
    return false;

  if (rcValue <= 900)
    return range.startStep == 0;
  if (rcValue >= 2100)
    return range.endStep >= 48;

  const uint16_t step = (uint16_t)(((uint32_t)(rcValue - 900) * 48U + 600U) / 1200U);
  return step >= range.startStep && step <= range.endStep;
}



// Gibt den aktiven Preset-Slot basierend auf den USER-Modi zurück.
uint8_t MSP::getActivePresetSlot() {
  
  for (uint8_t i = 1; i < MSP::USER_MODE_COUNT; i++) {
    const bool active = isUserModeActive(i);
    const uint8_t slot = settings_.getUserPresetSlot(i);
 
    if (active && slot != AppSettings::PRESET_SLOT_DISABLED) {
      return slot;    
    }
  }
  return AppSettings::PRESET_SLOT_DISABLED;
}



// Sendet das Ergebnis einer GoPro-Setting-Änderung an den Flight Controller.
void MSP::sendSetResult(uint8_t settingId, uint8_t status, const uint8_t* value, uint8_t valueLen) {
  uint8_t pl[20];
  if (valueLen > 16) valueLen = 16;
  pl[0] = settingId;
  pl[1] = status;
  pl[2] = valueLen;
  if (value && valueLen) memcpy(&pl[3], value, valueLen);
  responseV2(MSP2_GP_SET_RESULT, pl, (uint16_t)(3 + valueLen));
}

// Meldet einen einzelnen GoPro-Einstellungswert per MSP-v2.
void MSP::sendSettingsReport(uint8_t settingId, uint8_t settingValue) {
  uint8_t pl[4];
  uint8_t n = 0;
  pl[n++] = settingId;
  pl[n++] = settingValue;
  responseV2(MSP2_GP_SETTINGS_REPORT, pl, n);
}

// Meldet die begrenzte Liste unterstützter Werte einer GoPro-Einstellung.
void MSP::sendSettingCapabilitiesReport(uint8_t settingId, const uint8_t* values, uint8_t count) {
  if (count > 32) count = 32;

  uint8_t pl[34];
  pl[0] = settingId;
  pl[1] = count;
  if (count && values) memcpy(&pl[2], values, count);
  responseV2(MSP2_GP_SETTING_CAPABILITIES_REPORT, pl, (uint16_t)(count + 2));
}

// Gibt USER-Bereiche, Quelle und jeweils aktuellen RC-Aktivierungszustand aus.
void MSP::printUserModeRanges() const
{
  SerialDebug.printf("--- USER mode range mapping ---\n");

  for (uint8_t i = 0; i < USER_MODE_COUNT; i++) {
    if (!userModeRangeValid_[i]) {
      SerialDebug.printf("USER%u: not available\n", i + 1);
      continue;
    }

    const ModeRange& r = userModeRanges_[i];
    uint16_t current = 0;
    const bool haveCurrent = auxChannel(r.auxChannel, current);
    const uint16_t startUs = 900U + (uint16_t)r.startStep * 25U;
    const uint16_t endUs = 900U + (uint16_t)r.endStep * 25U;
    const char* source = userModeRangeOverride_[i] ? "TERMINAL" : "BETAFIGHT";

    SerialDebug.printf(
      "USER%u: AUX%u  %u..%u us  step=%u..%u  current=%s%u  source=%s  %s\n",
      i + 1,
      r.auxChannel + 1,
      startUs,
      endUs,
      r.startStep,
      r.endStep,
      haveCurrent ? "" : "--",
      haveCurrent ? current : 0,
      source,
      isUserModeActive(i) ? "ON" : "OFF");
  }
}
