/**
 * Esp32CamBridge.cpp – NimBLE Client, Scan, GATT, Notifies
 */

#include "Esp32CamBridge.h"
#include "AppLog.h"
#include "AppSettings.h"
#include "config.h"

#include <Preferences.h>

Esp32CamBridge *Esp32CamBridge::instance_ = nullptr;

// ---- Client callbacks ----
class BridgeClientCallbacks : public NimBLEClientCallbacks
{
  // Markiert den Verbindungsaufbau für die wartende Bridge.
  void onConnect(NimBLEClient * /*c*/) override
  {
    if (Esp32CamBridge::instance_)
    {
      Esp32CamBridge::instance_->connected_ = true;
      Serial.println(">>> onConnect");
    }
  }
  // Setzt Verbindungsdaten und Characteristic-Cache nach dem Trennen zurück.
  void onDisconnect(NimBLEClient * /*c*/, int reason) override
  {
    if (!Esp32CamBridge::instance_)
      return;
    Esp32CamBridge *bridge = Esp32CamBridge::instance_;
    bridge->connected_ = bridge->encrypted_ = bridge->bonded_ = false;
    bridge->presetsQueried_ = false;
    bridge->lastUserModeShutterState_ = -1;
    bridge->characteristics_.clear();
    bridge->msgAssembler_.reset();
    Serial.printf(">>> onDisconnect reason=%d\n", reason);
  }
  // Übernimmt Verschlüsselungs- und Bond-Status nach der Authentifizierung.
  void onAuthenticationComplete(NimBLEConnInfo &info) override
  {
    if (!Esp32CamBridge::instance_)
      return;
    Esp32CamBridge *b = Esp32CamBridge::instance_;
    b->encrypted_ = info.isEncrypted();
    b->bonded_ = info.isBonded();
    Serial.println(">>> Authentication complete");
  }
};

class BridgeScanCallbacks : public NimBLEScanCallbacks
{
  // Merkt sich ein angekündigtes Gerät, das den GoPro-BLE-Dienst anbietet.
  void onResult(const NimBLEAdvertisedDevice *advertisedDevice) override
  {
    if (!advertisedDevice)
      return;
    /*
        std::string found = advertisedDevice->getAddress().toString().c_str();
        if (found != Esp32CamBridge::instance_->bondedAddr_)
        {
          SerialDebug.printf("onResult::device::sc::skipped::not_bonded::%s\n", advertisedDevice->getAddress().toString().c_str());
          return;
        }
    */

    if (advertisedDevice->isAdvertisingService(NimBLEUUID(GoProBle::SERVICE)))
    {
      Esp32CamBridge::instance_->device_ = const_cast<NimBLEAdvertisedDevice *>(advertisedDevice);

      SerialDebug.printf("onResult::device::found::%s\n", advertisedDevice->getAddress().toString().c_str());

      NimBLEScan *scan = NimBLEDevice::getScan();
      if (scan->isScanning())
      {
        SerialDebug.printf("onResult::device::found::stopping\n");
        scan->stop();
      }
    }
    else
    {
      SerialDebug.printf("onResult::device::found::ignored::%s\n", advertisedDevice->getAddress().toString().c_str());
    }
  }
};

// Setzt BLE-Notifications zusammen und leitet vollständige Antworten an Camera weiter.
void bridgeNotifyCallback(NimBLERemoteCharacteristic *characteristic, uint8_t *data, size_t length, bool /*isNotify*/)
{
  Esp32CamBridge *b = Esp32CamBridge::instance_;
  if (!b || !characteristic || !data)
    return;

  // static: BLE host task stack is small; msg is ~2KB
  static uint8_t msg[MsgAssembler::kMax + 1];
  size_t msgLen = 0;
  const NimBLEUUID uuid = characteristic->getUUID();

  if (!b->msgAssembler_.feed(data, length, msg, msgLen))
    return;

  if (uuid.equals(NimBLEUUID(GoProBle::QUERY_RSP)))
  {
    b->cam_.onQueryResponse(msg, msgLen);
    return;
  }
  if (uuid.equals(NimBLEUUID(GoProBle::CMD_RSP)))
  {
    b->cam_.onCommandResponse(msg, msgLen);
    return;
  }
  if (uuid.equals(NimBLEUUID(GoProBle::SETTINGS_RSP)))
  {
    b->cam_.onSettingResponse(msg, msgLen);
    return;
  }
}

// ---- Construction / Setup ----
Esp32CamBridge::Esp32CamBridge() : blackmagicBle_(blackmagicCamera_)
{
  instance_ = this;
}

Esp32CamBridge::~Esp32CamBridge()
{
  if (client_)
  {
    if (client_->isConnected())
      client_->disconnect();
    NimBLEDevice::deleteClient(client_);
    client_ = nullptr;
  }
  if (instance_ == this)
    instance_ = nullptr;
}

bool Esp32CamBridge::begin()
{
  NimBLEDevice::init("");
  NimBLEDevice::setSecurityAuth(BLE_SM_PAIR_AUTHREQ_BOND | BLE_SM_PAIR_AUTHREQ_MITM);
  useBlackmagic_ = AppSettings::getCameraType() == AppSettings::CAMERA_BLACKMAGIC;
  NimBLEDevice::setSecurityIOCap(useBlackmagic_ ? BLE_HS_IO_KEYBOARD_ONLY : BLE_HS_IO_NO_INPUT_OUTPUT);
  NimBLEDevice::setSecurityInitKey(BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID);
  NimBLEDevice::setSecurityRespKey(BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID);
  if (useBlackmagic_ && !blackmagicBle_.begin())
    return false;
  return true;
}

// ---- Helpers ----
std::string Esp32CamBridge::uuidToStr(const NimBLEUUID &uuid)
{
  return std::string(uuid.toString().c_str());
}

bool Esp32CamBridge::waitForFlag(volatile bool &flag, uint32_t timeoutMs)
{
  uint32_t t0 = millis();
  while (!flag && millis() - t0 < timeoutMs)
    delay(10);
  return flag;
}

bool Esp32CamBridge::waitForCommandResponse(uint32_t timeoutMs)
{
  return cam_.cmdWait().wait(timeoutMs);
}

void Esp32CamBridge::rememberPeerName(const std::string &addr, const std::string &name)
{
  if (addr.empty() || name.empty())
    return;

  Preferences p;
  if (p.begin("goprobridge", false))
  {

    p.putString(peerKey(addr).c_str(), name.c_str());
    p.end();
  }
}

std::string Esp32CamBridge::getPeerName(const std::string &addr) const
{

  Preferences p;
  if (p.begin("goprobridge", true))
  {
    String s = p.getString(peerKey(addr).c_str(), "");
    p.end();
    if (s.length())
      return std::string(s.c_str());
  }
  return {};
}

// ---- Scan / Connect ----
bool Esp32CamBridge::scan(uint32_t timeoutMs)
{
  if (useBlackmagic_)
    return blackmagicBle_.scan(timeoutMs);
  SerialDebug.printf("scan\n");
  // AppLog::println("Scanning...");
  device_ = nullptr;
  NimBLEScan *scan = NimBLEDevice::getScan();
  scan->setScanCallbacks(new BridgeScanCallbacks(), false);
  scan->setActiveScan(true);
  scan->setInterval(45);
  scan->setWindow(15);
  scan->start(timeoutMs, false);
  return true;
}

bool Esp32CamBridge::finishConnect()
{

  wantConnected_ = true;
  presetsQueried_ = false;
  lastUserModeShutterState_ = -1;
  lastStatusQuery_ = millis();

  // Post-connect setup: always run after any successful connect path
  queryHardwareInfo();
  delay(50);
  registerStatusUpdates();
  delay(50);
  registerSettingUpdates();
  delay(50);
  cam_.queryWait().begin(GoProProtocol::Command::GET_SETTING_VALUES);
  if (!querySettings())
  {
    cam_.queryWait().clearDone();
    AppLog::println("Initial settings query failed: BLE TX failed");
  }
  else if (!cam_.queryWait().wait(3000))
  {
    AppLog::println("Initial settings query failed: BLE timeout / error");
  }
  delay(50);
  if (queryAvailablePresets())
    presetsQueried_ = true;
  delay(50);
  querySingleStatus(GoProProtocol::Status::CURRENT_PRESET_ID);

  return true;
}

bool Esp32CamBridge::connect()
{
  if (useBlackmagic_)
    return blackmagicBle_.connect();
  // check if we have a scan device and a client before attempting to connect
  if (!device_)
  {
    return false;
  }
  // check if we have a client before attempting to connect
  if (!client_)
  {
    client_ = NimBLEDevice::createClient();
    client_->setClientCallbacks(new BridgeClientCallbacks(), false);
  }
  else if (client_->isConnected())
  {
    return true;
  }

  if (!client_->connect(device_))
  {
    SerialDebug.printf("connect::failed");
    return false;
  }

  if (!waitForFlag(connected_, 3000))
  {
    SerialDebug.printf("connect::timeout");
    return false;
  }

  if (!client_->secureConnection())
  {
    SerialDebug.printf("secureConnection::failed");

    return false;
  }

  delay(200);

  if (!waitForFlag(encrypted_, 8000))
  {
    SerialDebug.printf("connect::auth::timeout");
    return false;
  }

  if (!setupNotifications())
  {
    return false;
  }

  lastPeerAddr_ = client_->getPeerAddress().toString();

  Serial.printf("connected to %s\n", lastPeerAddr_.c_str());

  return finishConnect();
}

bool Esp32CamBridge::connectBonded(int index)
{
  if (useBlackmagic_)
    return blackmagicBle_.connectBonded(index);
  int n = NimBLEDevice::getNumBonds();
  if (index < 0 || index >= n)
  {
    Serial.printf("Invalid bond index %d (0 … %d)\n", index, n - 1);
    return false;
  }
  NimBLEAddress addr = NimBLEDevice::getBondedAddress(index);
  Serial.printf("=== Connecting bonded [%d] %s ===\n", index, addr.toString().c_str());

  if (client_)
  {
    if (client_->isConnected())
      client_->disconnect();
    NimBLEDevice::deleteClient(client_);
    client_ = nullptr;
  }

  client_ = NimBLEDevice::createClient();
  client_->setClientCallbacks(new BridgeClientCallbacks(), false);

  if (!client_->connect(addr))
  {
    SerialDebug.printf("connect::failed");
    return false;
  }

  if (!waitForFlag(connected_, 3000))
  {
    SerialDebug.printf("connect::timeout");
    return false;
  }

  if (!client_->secureConnection())
  {
    SerialDebug.printf("secureConnection::failed");

    return false;
  }

  delay(200);

  if (!waitForFlag(encrypted_, 8000))
  {
    SerialDebug.printf("connect::auth::timeout");
    return false;
  }

  if (!setupNotifications())
  {
    return false;
  }

  lastPeerAddr_ = client_->getPeerAddress().toString();

  Serial.printf("connected to %s\n", lastPeerAddr_.c_str());

  return finishConnect();
}

int Esp32CamBridge::getNumBonds() const
{
  return NimBLEDevice::getNumBonds();
}

void Esp32CamBridge::disconnect()
{
  if (useBlackmagic_)
  {
    blackmagicBle_.disconnect();
    return;
  }
  wantConnected_ = false;

  if (client_ && client_->isConnected())
  {
    client_->disconnect();
    delay(50);
  }
}

void Esp32CamBridge::update()
{
  if (useBlackmagic_)
  {
    blackmagicBle_.update();
    return;
  }
  if (device_)
  {
    connect();
    return;
  }
  if (!client_)
  {

    if (!NimBLEDevice::getScan()->isScanning())
    {
      delay(200);
      scan(12000);
    }
  }
}

bool Esp32CamBridge::setupNotifications()
{

  client_->getServices(true);
  delay(200);
  NimBLERemoteService *service = client_->getService(goproUUID_);
  delay(200);
  if (!service)
  {
    SerialDebug.printf("connect::service::notfound");
    return false;
  }

  auto chars = service->getCharacteristics(true);

  for (auto *characteristic : chars)
  {

    characteristics_[uuidToStr(characteristic->getUUID())] = characteristic;

    if (characteristic && characteristic->canNotify())
    {
      if (characteristic->subscribe(true, bridgeNotifyCallback, true))
      {
        SerialDebug.printf("connect::subscribed::%s\n", characteristic->getUUID().toString().c_str());
      }
      else
      {
        SerialDebug.printf("connect::subscribe::failed::%s\n", characteristic->getUUID().toString().c_str());
      }
    }
  }

  return true;
}

bool Esp32CamBridge::writeChar(const char *uuid, const uint8_t *data, size_t len, bool response)
{
  if (!connected_ || !data || len == 0)
    return false;
  auto it = characteristics_.find(uuid);
  if (it == characteristics_.end() || !it->second)
  {
    Serial.printf("Characteristic %s not found\n", uuid);
    return false;
  }
  return it->second->writeValue(data, len, response);
}

bool Esp32CamBridge::sendCommand(const uint8_t *data, size_t len)
{
  if (!connected_)
  {
    Serial.println("sendCommand: not connected");
    return false;
  }
  const uint8_t cmdId = (len >= 2) ? data[1] : 0;
  cam_.cmdWait().begin(cmdId);
  if (!writeChar(GoProBle::CMD_REQ, data, len, false))
    return false;
  return cam_.cmdWait().wait(3000);
}

bool Esp32CamBridge::sendSession5KeepAlive()
{
  // HERO5 Session BLE keep-alive: Setting ID 0x5B / value 0x3D.
  // buildSetSetting() produces: 03 5B 01 3D.
  size_t n = cam_.buildSetSetting(0x5B, 0x3D, cmdBuf_);
  bool ok = sendCommand(cmdBuf_, n);
  SerialDebug.printf("[HERO5 SESSION KEEP-ALIVE] %s\n", ok ? "sent" : "failed");
  return ok;
}

bool Esp32CamBridge::shutter(bool on)
{
  if (useBlackmagic_)
  {
    Serial.println("[Blackmagic] REC/STOP command mapping is not configured yet.");
    return false;
  }
  size_t n = cam_.buildShutter(on, cmdBuf_);
  if (!n)
    return false;
  Serial.printf("\n=== SHUTTER %s ===\n", on ? "ON" : "OFF");
  bool ok = sendCommand(cmdBuf_, n);
  Serial.println(ok ? ">>> Shutter SUCCESS" : ">>> Shutter FAILED");
  return ok;
}

bool Esp32CamBridge::loadPreset(uint8_t index)
{
  if (!connected_)
  {
    return false;
  }

  if (index >= cam_.getPresetCount())
  {
    SerialDebug.printf("Load preset: invalid index %u (have %u)\n", index, cam_.getPresetCount());
    return false;
  }

  const uint32_t presetId = cam_.getPresetId(index);
  const uint32_t currentPresetId = cam_.getCurrentPresetId();
  if (presetId == currentPresetId)
  {
    return false;
  }
  else
  {
    SerialDebug.printf("  currentPresetId [%u] presetId=%u\n", currentPresetId, presetId);
  }

  const size_t n = cam_.buildLoadPreset(presetId, cmdBuf_);
  if (!n)
  {
    return false;
  }

  SerialDebug.printf("Load preset [%u] id=%lu\n", index, static_cast<unsigned long>(presetId));
  return sendCommand(cmdBuf_, n);
}

bool Esp32CamBridge::queryStatus()
{
  size_t n = cam_.buildQueryStatus(cmdBuf_);
  return n && writeChar(GoProBle::QUERY_REQ, cmdBuf_, n, true);
}

bool Esp32CamBridge::registerStatusUpdates()
{
  size_t n = cam_.buildRegisterStatusUpdates(cmdBuf_);
  return n && writeChar(GoProBle::QUERY_REQ, cmdBuf_, n, true);
}

bool Esp32CamBridge::querySettings()
{
  size_t n = cam_.buildQuerySettings(cmdBuf_);
  return n && writeChar(GoProBle::QUERY_REQ, cmdBuf_, n, true);
}

bool Esp32CamBridge::registerSettingUpdates()
{
  size_t n = cam_.buildRegisterSettingUpdates(cmdBuf_);
  return n && writeChar(GoProBle::QUERY_REQ, cmdBuf_, n, true);
}

bool Esp32CamBridge::queryHardwareInfo()
{
  size_t n = cam_.buildQueryHardwareInfo(cmdBuf_);
  if (!n)
    return false;
  bool ok = sendCommand(cmdBuf_, n);
  if (ok && !cam_.getModelName().empty())
  {
    AppLog::printf("  Modell : %s (nr %u)\n", cam_.getModelName().c_str(), cam_.getModelNumber());
    AppLog::printf("  FW     : %s\n", cam_.getFirmwareVersion().c_str());
    AppLog::printf("  Serial : %s\n", cam_.getSerialNumber().c_str());
    AppLog::printf("  lastPeerAddr_    : %s\n", lastPeerAddr_.c_str());
    rememberPeerName(lastPeerAddr_, cam_.getModelName());
  }
  else if (!ok)
    AppLog::println("Hardware info: no response / error");
  return ok;
}

bool Esp32CamBridge::queryAvailablePresets()
{
  if (!connected_)
  {
    AppLog::println("Get Available Presets: not connected");
    return false;
  }

  const size_t n = cam_.buildQueryAvailablePresets(cmdBuf_);
  if (!n)
    return false;

  SerialDebug.printf("[Preset] TX: ");
  SerialDebug.printHex(cmdBuf_, n);

  return writeChar(GoProBle::QUERY_REQ, cmdBuf_, n, true);
}

bool Esp32CamBridge::querySingleStatus(uint8_t queryId)
{
  size_t n = cam_.buildQuerySingleStatus(queryId, cmdBuf_);
  return n && writeChar(GoProBle::QUERY_REQ, cmdBuf_, n, true);
}

bool Esp32CamBridge::querySingleSetting(uint8_t queryId)
{
  size_t n = cam_.buildQuerySingleSetting(queryId, cmdBuf_);
  return n && writeChar(GoProBle::QUERY_REQ, cmdBuf_, n, true);
}

bool Esp32CamBridge::querySettingCapabilities(uint8_t settingId)
{
  size_t n = cam_.buildQuerySettingCapabilities(settingId, cmdBuf_);
  if (!n)
    return false;
  cam_.queryWait().begin(GoProProtocol::Command::GET_SETTING_CAPABILITIES);
  return writeChar(GoProBle::QUERY_REQ, cmdBuf_, n, true);
}

bool Esp32CamBridge::setSetting(uint8_t settingId, const uint8_t *value, uint8_t valueLen, uint8_t *statusOut, uint32_t timeoutMs)
{
  if (statusOut)
    *statusOut = 2;
  if (!connected_)
    return false;
  if (!value || valueLen != 1)
  {
    if (statusOut)
      *statusOut = 3;
    return false;
  }
  size_t n = cam_.buildSetSetting(settingId, value[0], cmdBuf_);
  if (!n)
  {
    if (statusOut)
      *statusOut = 3;
    return false;
  }
  cam_.settingWait().begin(settingId);
  if (!writeChar(GoProBle::SETTINGS, cmdBuf_, n, false))
  {
    if (statusOut)
      *statusOut = 1;
    return false;
  }
  if (!cam_.settingWait().wait(timeoutMs))
  {
    if (statusOut)
      *statusOut = cam_.settingWait().done() ? 1 : 4;
    return false;
  }
  if (statusOut)
    *statusOut = 0;

  cam_.queryWait().begin(GoProProtocol::Command::GET_SETTING_VALUES);
  if (!querySettings())
  {
    cam_.queryWait().clearDone();
    AppLog::println("Settings refresh after update failed: BLE TX failed");
  }
  else if (!cam_.queryWait().wait(3000))
  {
    AppLog::println("Settings refresh after update failed: BLE timeout / error");
  }

  return true;
}

bool Esp32CamBridge::applyUserModeShutter(bool active)
{
  if (useBlackmagic_)
    return false;
  const int8_t state = active ? 1 : 0;
  if (state == lastUserModeShutterState_)
    return false;

  lastUserModeShutterState_ = state;
  Serial.printf("[USER1] Shutter %s\n", active ? "ON" : "OFF");
  return shutter(active);
}

void Esp32CamBridge::printBonds()
{
  int n = NimBLEDevice::getNumBonds();
  AppLog::printf("=== Bonded devices (%d) ===\n", n);
  for (int i = 0; i < n; i++)
  {
    auto a = NimBLEDevice::getBondedAddress(i);
    std::string as = std::string(a.toString().c_str());
    AppLog::printf("  [%d] %s \"%s\"\n", i, a.toString().c_str(), getPeerName(as).c_str());
  }
}

bool Esp32CamBridge::deleteAllBonds()
{
  int n = NimBLEDevice::getNumBonds();
  for (int i = n - 1; i >= 0; i--)
    NimBLEDevice::deleteBond(NimBLEDevice::getBondedAddress(i));
  return true;
}

bool Esp32CamBridge::deleteBond(int index)
{
  int n = NimBLEDevice::getNumBonds();
  if (index < 0 || index >= n)
    return false;
  return NimBLEDevice::deleteBond(NimBLEDevice::getBondedAddress(index));
}

std::string Esp32CamBridge::peerKey(const std::string &addr)
{
  std::string hex;
  hex.reserve(12);
  for (char c : addr)
  {
    if (c != ':' && c != '-')
      hex.push_back(static_cast<char>(tolower(static_cast<unsigned char>(c))));
  }
  return std::string("gp_") + hex; // z.B. gp_aabbccddeeff
}

void Esp32CamBridge::printStatus() const
{
  if (useBlackmagic_)
  {
    blackmagicBle_.printStatus();
    return;
  }
  Serial.println(F("--- BLE Bridge Status ---"));

  const bool scanning = NimBLEDevice::getScan() &&
                        NimBLEDevice::getScan()->isScanning();

  const bool clientExists = (client_ != nullptr);
  const bool clientConn = clientExists && client_->isConnected();

  AppLog::printf("  connected_     : %s\n", connected_ ? "yes" : "no");
  AppLog::printf("  client->conn   : %s\n", clientConn ? "yes" : "no");
  AppLog::printf("  encrypted_     : %s\n", encrypted_ ? "yes" : "no");
  AppLog::printf("  bonded_        : %s\n", bonded_ ? "yes" : "no");
  AppLog::printf("  wantConnected_ : %s\n", wantConnected_ ? "yes" : "no");
  AppLog::printf("  scanning       : %s\n", scanning ? "yes" : "no");
  AppLog::printf("  client object  : %s\n", clientExists ? "yes" : "no");
  AppLog::printf("  scan device_   : %s\n", device_ ? "set" : "null");
  AppLog::printf("  characteristics: %u\n", (unsigned)characteristics_.size());
  AppLog::printf("  presetsQueried : %s\n", presetsQueried_ ? "yes" : "no");
  AppLog::printf("  bonds (NVS)    : %d\n", NimBLEDevice::getNumBonds());

  if (!lastPeerAddr_.empty() || !lastPeerName_.empty())
  {
    Serial.printf("  last peer      : %s  \"%s\"\n",
                  lastPeerAddr_.empty() ? "-" : lastPeerAddr_.c_str(),
                  lastPeerName_.empty() ? "-" : lastPeerName_.c_str());
  }

  if (clientConn)
  {
    Serial.printf("  peer address   : %s\n",
                  client_->getPeerAddress().toString().c_str());
  }

  if (cam_.getModelName().length() || !cam_.getModelName().empty())
  {
    // anpassen je nachdem ob getModelName() String oder std::string liefert
    Serial.printf("  camera model   : %s\n", cam_.getModelName().c_str());
  }

  Serial.println(F("-------------------------"));
}