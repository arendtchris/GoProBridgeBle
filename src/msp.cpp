#include "msp.h"
#include "SerialDebug.h"
#include "AppLog.h"

// Setzt den Parser beim Erzeugen auf den Zustand zum Suchen nach einem Frame.
MspParser::MspParser() { reset(); }

// Verwirft einen unvollständigen Frame und initialisiert Prüfsumme und Zustand neu.
void MspParser::reset()
{
  state = IDLE;
  idx = 0;
  frame = {};
  checksum = 0;
}

// Berechnet einen Schritt der DVB-S2-CRC für MSP-v2-Frames.
uint8_t MspParser::crc8_dvb_s2(uint8_t crc, uint8_t a)
{
  crc ^= a;
  for (int i = 0; i < 8; i++)
    crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0xD5) : (uint8_t)(crc << 1);
  return crc;
}

// Nimmt ein Byte entgegen und gibt true zurück, sobald ein vollständiger Frame vorliegt.
bool MspParser::feed(uint8_t inputbyte, MspFrame &out)
{
  switch (state)
  {
  case IDLE:
    if (inputbyte == '$')
      state = HEADER_START;
    break;
  case HEADER_START:
    if (inputbyte == 'M')
    {
      frame.isV2 = false;
      state = HEADER_M;
    }
    else if (inputbyte == 'X')
    {
      frame.isV2 = true;
      state = HEADER_M;
    }
    else
      state = IDLE;
    break;
  case HEADER_M:
    if (inputbyte == '<' || inputbyte == '>')
    {
      frame.direction = inputbyte;
      state = HEADER_DIR;
    }
    else
      state = IDLE;
    break;
  case HEADER_DIR:
    if (!frame.isV2)
    {
      frame.size = inputbyte;
      checksum = inputbyte;
      state = HEADER_SIZE;
    }
    else
    {
      checksum = crc8_dvb_s2(0, inputbyte);
      state = HEADER_CMD;
    }
    break;
  case HEADER_SIZE:
    frame.cmd = inputbyte;
    checksum ^= inputbyte;
    idx = 0;
    state = (frame.size > 0) ? PAYLOAD : CHECKSUM;
    break;
  case HEADER_CMD:
    frame.cmd = inputbyte;
    checksum = crc8_dvb_s2(checksum, inputbyte);
    state = HEADER_CMD_H;
    break;
  case HEADER_CMD_H:
    frame.cmd |= (uint16_t)inputbyte << 8;
    checksum = crc8_dvb_s2(checksum, inputbyte);
    idx = 0;
    state = HEADER_SIZE_H;
    break;
  case HEADER_SIZE_H:
    if (idx == 0)
    {
      frame.size = inputbyte;
      checksum = crc8_dvb_s2(checksum, inputbyte);
      idx = 1;
    }
    else
    {
      frame.size |= (uint16_t)inputbyte << 8;
      checksum = crc8_dvb_s2(checksum, inputbyte);
      idx = 0;
      state = (frame.size > 0) ? PAYLOAD : CHECKSUM;
    }
    break;
  case PAYLOAD:
    if (idx < frame.size)
    {
      if (idx < sizeof(frame.payload))
        frame.payload[idx] = inputbyte;
      idx++;
      checksum = frame.isV2 ? crc8_dvb_s2(checksum, inputbyte) : (uint8_t)(checksum ^ inputbyte);
    }
    if (idx >= frame.size)
      state = CHECKSUM;
    break;
  case CHECKSUM:
    frame.checksum = inputbyte;
    frame.valid = (inputbyte == checksum);
    state = IDLE;
    out = frame;
    return true;
  }
  return false;
}

// Bindet den MSP-Zugriff an Einstellungen und übernimmt den Debug-Startzustand.
MSP::MSP(AppSettings &settings, bool debug)
    : settings_(settings), port(nullptr), debugEnabled(debug), frameCb(nullptr) {}

// Lädt persistierte USER-Modus-Bereiche in den flüchtigen Laufzeitzustand.
void MSP::loadSettings()
{
  for (uint8_t i = 0; i < USER_MODE_COUNT; i++)
  {
    uint8_t aux = 0, start = 0, end = 0;
    if (settings_.getUserModeOverride(i, aux, start, end))
    {
      setUserModeRange(i, {aux, start, end});
      userModeRangeOverride_[i] = true;
    }
  }
}

// Initialisiert UART und setzt Parser, RC-Cache sowie USER-Bereiche zurück.
void MSP::begin(HardwareSerial &serial, int8_t rxPin, int8_t txPin, uint32_t baud)
{
  port = &serial;
  port->begin(baud, SERIAL_8N1, rxPin, txPin);
  parser.reset();
  rcChannelCount_ = 0;
  rcValuesValid_ = false;
  modeRangesReceived_ = false;
  for (uint8_t i = 0; i < USER_MODE_COUNT; i++)
  {
    userModeRanges_[i] = {};
    userModeRangeValid_[i] = false;
    userModeRangeOverride_[i] = false;
  }
  loadSettings();
}

// Liest verfügbare UART-Bytes, aktualisiert Caches und ruft den Frame-Callback auf.
void MSP::update()
{
  if (!port)
    return;

  while (port->available())
  {
    uint8_t b = port->read();

    if (parser.feed(b, last))
    {
      if (last.valid)
      {
        if (last.cmd == MSP_RC)
          cacheRc(last);
        else if (last.cmd == MSP_MODE_RANGES)
          parseModeRanges(last);
      }

      if (debugEnabled)
        printFrame(last);
      if (frameCb)
        frameCb(last);
    }
  }
}

 
// Serialisiert und sendet einen MSP-v1-Frame mit Richtung und XOR-Prüfsumme.
void MSP::messageV1(uint8_t cmd, const uint8_t *payload, uint8_t size, char direction)
{
  if (!port)
    return;

  uint8_t checksum = size ^ cmd;

  port->write('$');
  port->write('M');
  port->write(direction);
  port->write(size);
  port->write(cmd);

  for (uint8_t i = 0; i < size; i++)
  {
    const uint8_t value = payload ? payload[i] : 0;
    port->write(value);
    checksum ^= value;
  }

  port->write(checksum);
}

// Sendet einen MSP-v1-Request an den Flight Controller.
void MSP::requestV1(uint8_t cmd, const uint8_t *payload, uint8_t size)
{
  messageV1(cmd, payload, size, '<');
}

// Sendet eine MSP-v1-Antwort in Richtung des verbundenen Gegenübers.
void MSP::responseV1(uint8_t cmd, const uint8_t *payload, uint8_t size)
{
  messageV1(cmd, payload, size, '>');
}

// Serialisiert und sendet einen MSP-v2-Frame mit DVB-S2-Prüfsumme.
void MSP::messageV2(uint16_t cmd, const uint8_t *payload, uint16_t size, char direction)
{
  if (!port)
    return;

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

  for (uint16_t i = 0; i < size; i++)
  {
    port->write(payload[i]);
    checksum = crc8(checksum, payload[i]);
  }
  port->write(checksum);
}

// Sendet einen MSP-v2-Request an den Flight Controller.
void MSP::requestV2(uint16_t cmd, const uint8_t *payload, uint16_t size)
{
  messageV2(cmd, payload, size, '<');
}

// Sendet eine MSP-v2-Antwort in Richtung des verbundenen Gegenübers.
void MSP::responseV2(uint16_t cmd, const uint8_t *payload, uint16_t size)
{
  messageV2(cmd, payload, size, '>');
}

// Sendet einen begrenzten DisplayPort-Text für eine Zeile und Spalte.
void MSP::sendDisplayPortWrite(uint8_t row, uint8_t col, uint8_t attribute, const char *text)
{
  if (!text)
    return;

  constexpr uint8_t MAX_TEXT_LEN = 30;
  uint8_t len = strlen(text);
  if (len > MAX_TEXT_LEN)
    len = MAX_TEXT_LEN;

  uint8_t payload[MAX_TEXT_LEN + 4];
  payload[0] = MSP_DP_WRITE_STRING;
  payload[1] = row;
  payload[2] = col;
  payload[3] = attribute;
  memcpy(&payload[4], text, len);

  responseV1(MSP_DISPLAYPORT, payload, (uint8_t)(len + 4));
}

// Sendet den DisplayPort-Befehl zum Zeichnen der vorbereiteten Anzeige.
void MSP::sendDisplayPortDraw()
{
  const uint8_t payload[] = {MSP_DP_DRAW_SCREEN};
  responseV1(MSP_DISPLAYPORT, payload, sizeof(payload));
}

// Aktualisiert eine benutzerdefinierte OSD-Zeile über MSP-v2.
void MSP::sendCustomOsd(uint8_t index, const char *text)
{
  if (index >= CUSTOM_MSG_MAX_NUM || !text)
    return;

  uint8_t payload[18];
  uint8_t len = strlen(text);
  if (len > 16)
    len = 16;
  payload[0] = MSP2TEXT_CUSTOM_MSG_0 + index;
  payload[1] = len;
  memcpy(&payload[2], text, len);
  requestV2(MSP2_SET_TEXT, payload, (uint16_t)(len + 2));
}

// Sendet alle nichtleeren benutzerdefinierten OSD-Zeilen.
void MSP::sendCustomOsdAll(const char *texts[CUSTOM_MSG_MAX_NUM])
{
  for (uint8_t i = 0; i < CUSTOM_MSG_MAX_NUM; i++)
    if (texts[i] && texts[i][0])
      sendCustomOsd(i, texts[i]);
}

// Gibt Frame-Metadaten und bekannte Status-, RC- oder DisplayPort-Payloads aus.
void MSP::printFrame(const MspFrame &f)
{
 

  SerialDebug.printf("[MSP %s] dir=%c   %s: (0x%04X %u)  size=%u  %s\n", f.isV2 ? "v2" : "v1", f.direction, mspCmdToString(f.cmd), f.cmd, f.cmd, f.size, f.valid ? "OK" : "CRC-FAIL");
  if (!f.valid)
  {
    SerialDebug.printf("invalid frame\n");
    return;
  }

  switch (f.cmd)
  {

  case MSP_STATUS:
  {
    uint32_t armed = f.payload[6];
    SerialDebug.printf("STATUS: %s\n", (armed & 0x01) ? "ARMED" : "DISARMED");
       SerialDebug.printHex(f.payload, f.size);
    break;
  }
  case MSP_RC:
  {
    return;
    uint8_t channels = f.size / 2;
    SerialDebug.printf("  → RC (%u channels):\n", channels);
    for (uint8_t i = 0; i < channels; i++)
    {
      uint16_t val = f.payload[i * 2] | ((uint16_t)f.payload[i * 2 + 1] << 8);
      if (i < 4)
      {
        const char *name[] = {"Roll", "Pitch", "Yaw", "Throttle"};
        SerialDebug.printf("     %s: %u\n", name[i], val);
      }
      else
      {
        const char *state = val < 1300 ? "LOW" : val > 1700 ? "HIGH"
                                                            : "MID";
        SerialDebug.printf("     AUX%u: %u [%s]\n", i - 3, val, state);
      }
    }

    for (uint8_t i = 0; i < USER_MODE_COUNT; i++)
    {
      if (userModeRangeValid_[i])
      {
        SerialDebug.printf("     USER%u: AUX%u %s\n", i + 1, userModeRanges_[i].auxChannel + 1, isUserModeActive(i) ? "ON" : "OFF");
      }
    }
    break;
  }
  case MSP_MODE_RANGES:
  {
    for (uint8_t i = 0; i < USER_MODE_COUNT; i++)
    {
      if (userModeRangeValid_[i])
      {
        const ModeRange &r = userModeRanges_[i];
        SerialDebug.printf("  → USER%u: AUX%u  step=%u..%u\n", i + 1, r.auxChannel + 1, r.startStep, r.endStep);
      }
    }
    break;
  }
  case MSP_DISPLAYPORT:
  {
    uint8_t subcmd = f.payload[0];
    switch (subcmd)
    {
    case MSP_DP_HEARTBEAT:
      SerialDebug.printf("  → DP: HEARTBEAT\n");
      break;
    case MSP_DP_RELEASE:
      SerialDebug.printf("  → DP: RELEASE\n");
      break;
    case MSP_DP_CLEAR_SCREEN:
      SerialDebug.printf("  → DP: CLEAR_SCREEN\n");
      break;
    case MSP_DP_WRITE_STRING:
    {
      if (f.size < 5)
      {
        SerialDebug.printf("  → DP: WRITE_STRING (truncated)\n");
        break;
      }
      uint8_t row = f.payload[1];
      uint8_t col = f.payload[2];
      uint8_t attr = f.payload[3];
      char str[32] = {0};
      uint8_t len = f.size - 4;
      if (len > 30)
        len = 30;
      memcpy(str, &f.payload[4], len);
      bool blink = (attr & 0x40) != 0;
      uint8_t font = attr & 0x03;
      SerialDebug.printf("  → DP: WRITE_STRING  row=%u  col=%u  font=%u%s  \"%s\"\n",
                         row, col, font, blink ? " BLINK" : "", str);
      break;
    }
    case MSP_DP_DRAW_SCREEN:
      SerialDebug.printf("  → DP: DRAW_SCREEN\n");
      break;
    case MSP_DP_OPTIONS:
      if (f.size >= 2)
        SerialDebug.printf("  → DP: OPTIONS  mode=%u\n", f.payload[1]);
      else
        SerialDebug.printf("  → DP: OPTIONS\n");
      break;
    case MSP_DP_SYS:
      if (f.size >= 4)
        SerialDebug.printf("  → DP: SYS  row=%u  col=%u  element=%u\n",
                           f.payload[1], f.payload[2], f.payload[3]);
      else
        SerialDebug.printf("  → DP: SYS\n");
      break;
    default:
      SerialDebug.printf("  → DP: UNKNOWN subcmd=%u\n", subcmd);
      break;
    }
    break;
  }
  default:
  {
    if(f.size > 0)
      SerialDebug.printHex(f.payload, f.size);
    break;
  }
  }
}

// Aktualisiert die DVB-S2-CRC mit einem Byte.
uint8_t MSP::crc8(uint8_t crc, uint8_t a)
{
  crc ^= a;
  for (int i = 0; i < 8; i++)
    crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0xD5) : (uint8_t)(crc << 1);
  return crc;
}

// Liest das ARM-Flag aus einem gültigen MSP_STATUS-Frame.
bool MSP::isArmed(const MspFrame &f) const
{
  if (f.cmd != MSP_STATUS)
    return false;
  return (f.payload[6] & 0x01) != 0;
}

// Prüft, ob der Frame gültige RC-Kanalwerte enthält.
bool MSP::isRcFrame(const MspFrame &f) const
{
  return f.valid && f.cmd == MSP_RC && f.size >= 2;
}

// Übernimmt RC-Werte aus einem extern geparsten Frame in den internen Cache.
void MSP::applyRcFrame(const MspFrame &f)
{
  cacheRc(f);
}

// Fragt die USER-Modusbereiche nur an, wenn noch keine Antwort vorliegt.
void MSP::requestModeRanges()
{
  if (!modeRangesReceived_)
    requestV1((uint8_t)MSP_MODE_RANGES);
}

// Setzt einen gültigen USER-Bereich im Arbeitsspeicher, ohne ihn zu persistieren.
void MSP::setUserModeRange(uint8_t userIndex, const ModeRange &range)
{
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
void MSP::setUserModeOverride(uint8_t userIndex, const ModeRange &range)
{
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
void MSP::clearUserModeOverride(uint8_t userIndex)
{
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
void MSP::parseModeRanges(const MspFrame &f)
{
  if (!f.valid || f.cmd != MSP_MODE_RANGES)
    return;

  modeRangesReceived_ = true;
  if (f.size < 4)
    return;

  const uint16_t count = f.size / 4;

  for (uint16_t i = 0; i < count; i++)
  {
    const uint16_t off = i * 4;
    const uint8_t modeId = f.payload[off + 0];

    uint8_t userIndex = 0xFF;
    if (modeId == MODE_USER1)
      userIndex = 0;
    else if (modeId == MODE_USER2)
      userIndex = 1;
    else if (modeId == MODE_USER3)
      userIndex = 2;
    else if (modeId == MODE_USER4)
      userIndex = 3;

    if (userIndex == 0xFF || userModeRangeOverride_[userIndex])
      continue;

    ModeRange &range = userModeRanges_[userIndex];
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
const MSP::ModeRange &MSP::userModeRange(uint8_t userIndex) const
{
  static const ModeRange invalidRange = {};
  if (userIndex >= USER_MODE_COUNT || !userModeRangeValid_[userIndex])
    return invalidRange;
  return userModeRanges_[userIndex];
}

// Kopiert gültige RC-Kanäle in den begrenzten internen Cache.
void MSP::cacheRc(const MspFrame &f)
{
  if (!isRcFrame(f))
    return;

  uint8_t count = f.size / 2;
  if (count > MAX_RC_CHANNELS)
    count = MAX_RC_CHANNELS;

  for (uint8_t i = 0; i < count; i++)
  {
    const uint16_t off = (uint16_t)i * 2;
    rcValues_[i] = (uint16_t)f.payload[off] | ((uint16_t)f.payload[off + 1] << 8);
  }

  rcChannelCount_ = count;
  rcValuesValid_ = true;
}

// Liest einen AUX-Kanal aus dem zuletzt gespeicherten RC-Frame.
bool MSP::auxChannel(uint8_t auxIndex, uint16_t &value) const
{
  if (!rcValuesValid_ || auxIndex >= (MAX_RC_CHANNELS - 4))
    return false;

  const uint8_t rcIndex = 4 + auxIndex;
  if (rcIndex >= rcChannelCount_)
    return false;

  value = rcValues_[rcIndex];
  return true;
}

// Prüft, ob der gecachte AUX-Wert innerhalb des angegebenen USER-Bereichs liegt.
bool MSP::isUserModeActive(uint8_t userIndex) const
{
  if (userIndex >= USER_MODE_COUNT || !userModeRangeValid_[userIndex] || !rcValuesValid_)
    return false;

  const ModeRange &range = userModeRanges_[userIndex];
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
uint8_t MSP::getActivePresetSlot()
{

  for (uint8_t i = 1; i < MSP::USER_MODE_COUNT; i++)
  {
    const bool active = isUserModeActive(i);
    const uint8_t slot = settings_.getUserPresetSlot(i);

    if (active && slot != AppSettings::PRESET_SLOT_DISABLED)
    {
      return slot;
    }
  }
  return AppSettings::PRESET_SLOT_DISABLED;
}

// Sendet das Ergebnis einer GoPro-Setting-Änderung an den Flight Controller.
void MSP::sendSetResult(uint8_t settingId, uint8_t status, const uint8_t *value, uint8_t valueLen)
{
  uint8_t pl[20];
  if (valueLen > 16)
    valueLen = 16;
  pl[0] = settingId;
  pl[1] = status;
  pl[2] = valueLen;
  if (value && valueLen)
    memcpy(&pl[3], value, valueLen);
  responseV2(MSP2_GP_SET_RESULT, pl, (uint16_t)(3 + valueLen));
}

// Meldet einen einzelnen GoPro-Einstellungswert per MSP-v2.
void MSP::sendSettingsReport(uint8_t settingId, uint8_t settingValue)
{
  uint8_t pl[4];
  uint8_t n = 0;
  pl[n++] = settingId;
  pl[n++] = settingValue;
  responseV2(MSP2_GP_SETTINGS_REPORT, pl, n);
}

// Meldet die begrenzte Liste unterstützter Werte einer GoPro-Einstellung.
void MSP::sendSettingCapabilitiesReport(uint8_t settingId, const uint8_t *values, uint8_t count)
{
  if (count > 32)
    count = 32;

  uint8_t pl[34];
  pl[0] = settingId;
  pl[1] = count;
  if (count && values)
    memcpy(&pl[2], values, count);
  responseV2(MSP2_GP_SETTING_CAPABILITIES_REPORT, pl, (uint16_t)(count + 2));
}

// Gibt USER-Bereiche, Quelle und jeweils aktuellen RC-Aktivierungszustand aus.
void MSP::printUserModeRanges() const
{
  AppLog::printf("--- USER mode range mapping ---\n");

  for (uint8_t i = 0; i < USER_MODE_COUNT; i++)
  {
    if (!userModeRangeValid_[i])
    {
      AppLog::printf("USER%u: not available\n", i + 1);
      continue;
    }

    const ModeRange &r = userModeRanges_[i];
    uint16_t current = 0;
    const bool haveCurrent = auxChannel(r.auxChannel, current);
    const uint16_t startUs = 900U + (uint16_t)r.startStep * 25U;
    const uint16_t endUs = 900U + (uint16_t)r.endStep * 25U;
    const char *source = userModeRangeOverride_[i] ? "TERMINAL" : "BETAFIGHT";

    AppLog::printf(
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


// In msp.cpp:
const char* MSP::mspCmdToString(uint16_t cmd)
{
  switch (cmd) {
    // MSP V1
    case MSP_API_VERSION:                return "MSP_API_VERSION";
    case MSP_FC_VARIANT:                 return "MSP_FC_VARIANT";
    case MSP_FC_VERSION:                 return "MSP_FC_VERSION";
    case MSP_BOARD_INFO:                 return "MSP_BOARD_INFO";
    case MSP_BUILD_INFO:                 return "MSP_BUILD_INFO";
    case MSP_NAME:                       return "MSP_NAME";
    case MSP_BATTERY_CONFIG:             return "MSP_BATTERY_CONFIG";
    case MSP_MODE_RANGES:                return "MSP_MODE_RANGES";
    case MSP_FEATURE_CONFIG:             return "MSP_FEATURE_CONFIG";
    case MSP_BOARD_ALIGNMENT_CONFIG:     return "MSP_BOARD_ALIGNMENT_CONFIG";
    case MSP_CURRENT_METER_CONFIG:       return "MSP_CURRENT_METER_CONFIG";
    case MSP_MIXER_CONFIG:               return "MSP_MIXER_CONFIG";
    case MSP_RX_CONFIG:                  return "MSP_RX_CONFIG";
    case MSP_LED_COLORS:                 return "MSP_LED_COLORS";
    case MSP_LED_STRIP_CONFIG:           return "MSP_LED_STRIP_CONFIG";
    case MSP_RSSI_CONFIG:                return "MSP_RSSI_CONFIG";
    case MSP_ADJUSTMENT_RANGES:          return "MSP_ADJUSTMENT_RANGES";
    case MSP_CF_SERIAL_CONFIG:           return "MSP_CF_SERIAL_CONFIG";
    case MSP_VOLTAGE_METER_CONFIG:       return "MSP_VOLTAGE_METER_CONFIG";
    case MSP_SONAR_ALTITUDE:             return "MSP_SONAR_ALTITUDE";
    case MSP_PID_CONTROLLER:             return "MSP_PID_CONTROLLER";
    case MSP_ARMING_CONFIG:              return "MSP_ARMING_CONFIG";
    case MSP_RX_MAP:                     return "MSP_RX_MAP";
    case MSP_DATAFLASH_SUMMARY:          return "MSP_DATAFLASH_SUMMARY";
    case MSP_DATAFLASH_READ:             return "MSP_DATAFLASH_READ";
    case MSP_FAILSAFE_CONFIG:            return "MSP_FAILSAFE_CONFIG";
    case MSP_RXFAIL_CONFIG:              return "MSP_RXFAIL_CONFIG";
    case MSP_SDCARD_SUMMARY:             return "MSP_SDCARD_SUMMARY";
    case MSP_BLACKBOX_CONFIG:            return "MSP_BLACKBOX_CONFIG";
    case MSP_TRANSPONDER_CONFIG:         return "MSP_TRANSPONDER_CONFIG";
    case MSP_OSD_CONFIG:                 return "MSP_OSD_CONFIG";
    case MSP_OSD_CHAR_READ:              return "MSP_OSD_CHAR_READ";
    case MSP_VTX_CONFIG:                 return "MSP_VTX_CONFIG";
    case MSP_ADVANCED_CONFIG:            return "MSP_ADVANCED_CONFIG";
    case MSP_FILTER_CONFIG:              return "MSP_FILTER_CONFIG";
    case MSP_PID_ADVANCED:               return "MSP_PID_ADVANCED";
    case MSP_SENSOR_CONFIG:              return "MSP_SENSOR_CONFIG";
    case MSP_CAMERA_CONTROL:             return "MSP_CAMERA_CONTROL";
    case MSP_STATUS:                     return "MSP_STATUS";
    case MSP_RAW_IMU:                    return "MSP_RAW_IMU";
    case MSP_SERVO:                      return "MSP_SERVO";
    case MSP_MOTOR:                      return "MSP_MOTOR";
    case MSP_RC:                         return "MSP_RC";
    case MSP_RAW_GPS:                    return "MSP_RAW_GPS";
    case MSP_COMP_GPS:                   return "MSP_COMP_GPS";
    case MSP_ATTITUDE:                   return "MSP_ATTITUDE";
    case MSP_ALTITUDE:                   return "MSP_ALTITUDE";
    case MSP_ANALOG:                     return "MSP_ANALOG";
    case MSP_RC_TUNING:                  return "MSP_RC_TUNING";
    case MSP_PID:                        return "MSP_PID";
    case MSP_BOXNAMES:                   return "MSP_BOXNAMES";
    case MSP_PIDNAMES:                   return "MSP_PIDNAMES";
    case MSP_WP:                         return "MSP_WP";
    case MSP_BOXIDS:                     return "MSP_BOXIDS";
    case MSP_SERVO_CONFIGURATIONS:       return "MSP_SERVO_CONFIGURATIONS";
    case MSP_NAV_STATUS:                 return "MSP_NAV_STATUS";
    case MSP_NAV_CONFIG:                 return "MSP_NAV_CONFIG";
    case MSP_MOTOR_3D_CONFIG:            return "MSP_MOTOR_3D_CONFIG";
    case MSP_RC_DEADBAND:                return "MSP_RC_DEADBAND";
    case MSP_SENSOR_ALIGNMENT:           return "MSP_SENSOR_ALIGNMENT";
    case MSP_LED_STRIP_MODECOLOR:        return "MSP_LED_STRIP_MODECOLOR";
    case MSP_VOLTAGE_METERS:             return "MSP_VOLTAGE_METERS";
    case MSP_CURRENT_METERS:             return "MSP_CURRENT_METERS";
    case MSP_BATTERY_STATE:              return "MSP_BATTERY_STATE";
    case MSP_MOTOR_CONFIG:               return "MSP_MOTOR_CONFIG";
    case MSP_GPS_CONFIG:                 return "MSP_GPS_CONFIG";
    case MSP_COMPASS_CONFIG:             return "MSP_COMPASS_CONFIG";
    case MSP_ESC_SENSOR_DATA:            return "MSP_ESC_SENSOR_DATA";
    case MSP_GPS_RESCUE:                 return "MSP_GPS_RESCUE";
    case MSP_GPS_RESCUE_PIDS:            return "MSP_GPS_RESCUE_PIDS";
    case MSP_VTXTABLE_BAND:              return "MSP_VTXTABLE_BAND";
    case MSP_VTXTABLE_POWERLEVEL:        return "MSP_VTXTABLE_POWERLEVEL";
    case MSP_MOTOR_TELEMETRY:            return "MSP_MOTOR_TELEMETRY";
    case MSP_SIMPLIFIED_TUNING:          return "MSP_SIMPLIFIED_TUNING";
    case MSP_CALCULATE_SIMPLIFIED_PID:   return "MSP_CALCULATE_SIMPLIFIED_PID";
    case MSP_CALCULATE_SIMPLIFIED_GYRO:  return "MSP_CALCULATE_SIMPLIFIED_GYRO";
    case MSP_CALCULATE_SIMPLIFIED_DTERM: return "MSP_CALCULATE_SIMPLIFIED_DTERM";
    case MSP_VALIDATE_SIMPLIFIED_TUNING: return "MSP_VALIDATE_SIMPLIFIED_TUNING";
    case MSP_STATUS_EX:                  return "MSP_STATUS_EX";
    case MSP_UID:                        return "MSP_UID";
    case MSP_GPSSVINFO:                  return "MSP_GPSSVINFO";
    case MSP_GPSSTATISTICS:              return "MSP_GPSSTATISTICS";
    case MSP_ATTITUDE_QUATERNION:        return "MSP_ATTITUDE_QUATERNION";
    case MSP_OSD_VIDEO_CONFIG:           return "MSP_OSD_VIDEO_CONFIG";
    case MSP_DISPLAYPORT:                return "MSP_DISPLAYPORT";
    case MSP_BEEPER_CONFIG:              return "MSP_BEEPER_CONFIG";
    case MSP_TX_INFO:                    return "MSP_TX_INFO";
    case MSP_OSD_CANVAS:                 return "MSP_OSD_CANVAS";
    case MSP_MULTIPLE_MSP:               return "MSP_MULTIPLE_MSP";
    case MSP_MODE_RANGES_EXTRA:          return "MSP_MODE_RANGES_EXTRA";
    case MSP_ACC_TRIM:                   return "MSP_ACC_TRIM";
    case MSP_SERVO_MIX_RULES:            return "MSP_SERVO_MIX_RULES";
    case MSP_RTC:                        return "MSP_RTC";
    case MSP_DEBUGMSG:                   return "MSP_DEBUGMSG";
    case MSP_DEBUG:                      return "MSP_DEBUG";

    // MSP V2
    case MSP2_SET_TEXT:                  return "MSP2_SET_TEXT";
    case MSP2_GP_SET_SETTING:            return "MSP2_GP_SET_SETTING";
    case MSP2_GP_SET_RESULT:             return "MSP2_GP_SET_RESULT";
    case MSP2_GP_GET_SETTINGS:           return "MSP2_GP_GET_SETTINGS";
    case MSP2_GP_SETTINGS_REPORT:        return "MSP2_GP_SETTINGS_REPORT";

    default:                             return "MSP_UNKNOWN";
  }
}