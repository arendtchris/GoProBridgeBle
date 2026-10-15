/**
 * Esp32CamBridge.cpp – NimBLE Client, Scan, GATT, Notifies
 */

#include "Esp32CamBridge.h"
#include "AppLog.h"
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
    Esp32CamBridge *b = Esp32CamBridge::instance_;
    b->connected_ = b->encrypted_ = b->bonded_ = false;
    b->presetsQueried_ = false;
    b->lastUserModeShutterState_ = -1;
    b->characteristics_.clear();
    b->msgAssembler_.reset();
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
    if (advertisedDevice->isAdvertisingService(NimBLEUUID(GoProBle::SERVICE)))
    {
      Esp32CamBridge::instance_->device_ = const_cast<NimBLEAdvertisedDevice *>(advertisedDevice);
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
Esp32CamBridge::Esp32CamBridge()
{
  instance_ = this;
  loadNameStore();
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
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);
  NimBLEDevice::setSecurityInitKey(BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID);
  NimBLEDevice::setSecurityRespKey(BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID);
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

// ---- NVS peer names ----
void Esp32CamBridge::loadNameStore()
{
  Preferences p;
  if (!p.begin("goprobridge", true))
    return;
  p.end();
}

void Esp32CamBridge::saveNameStore()
{
  Preferences p;
  if (!p.begin("goprobridge", false))
    return;
  for (auto &kv : peerNames_)
  {
    p.putString(kv.first.c_str(), kv.second.c_str());
  }
  p.end();
}

void Esp32CamBridge::rememberPeerName(const std::string &addr, const std::string &name)
{
  if (addr.empty() || name.empty())
    return;
  peerNames_[addr] = name;
  Preferences p;
  if (p.begin("goprobridge", false))
  {
    p.putString(addr.c_str(), name.c_str());
    p.end();
  }
}

std::string Esp32CamBridge::getPeerName(const std::string &addr) const
{
  auto it = peerNames_.find(addr);
  if (it != peerNames_.end())
    return it->second;
  Preferences p;
  if (p.begin("goprobridge", true))
  {
    String s = p.getString(addr.c_str(), "");
    p.end();
    if (s.length())
      return std::string(s.c_str());
  }
  return {};
}

// ---- Scan / Connect ----
bool Esp32CamBridge::scan(uint32_t timeoutMs)
{
  AppLog::println("Scanning...");
  device_ = nullptr;
  NimBLEScan *scan = NimBLEDevice::getScan();
  scan->setScanCallbacks(new BridgeScanCallbacks(), false);
  scan->setActiveScan(true);
  scan->setInterval(45);
  scan->setWindow(15);
  scan->start(timeoutMs, false);

  uint32_t t0 = millis();
  while (!device_ && millis() - t0 < timeoutMs + 500)
    delay(50);
  scan->stop();

  if (!device_)
  {
    AppLog::println("No GoPro found.");
    return false;
  }
  AppLog::printf("Found: %s\n", device_->getAddress().toString().c_str());
  return true;
}

bool Esp32CamBridge::finishConnect()
{
  if (!client_)
  {
    Serial.println("finishConnect: no client");
    return false;
  }
  if (!waitForFlag(connected_, 3000))
  {
    Serial.println("Timeout: onConnect");
    return false;
  }
  client_->secureConnection();

  Serial.println("*** Connected ***");

  if (!waitForFlag(encrypted_, 8000))
    Serial.println("!!! Timeout: encryption not reached");

  delay(200);

  client_->getServices(true);

  NimBLERemoteService *service = nullptr;
  for (int attempt = 0; attempt < 5 && !service; attempt++)
  {
    service = client_->getService(goproUUID_);
    if (!service)
    {
      Serial.printf("FEA6 not ready yet, retry %d/5...\n", attempt + 1);
      delay(150);
      client_->getServices(true);
    }
  }

  if (!service)
  {
    Serial.println("FEA6 service not found");
    Serial.println("Note: Open GoPro (FEA6) typically HERO9+; HERO7 not supported.");
    characteristics_.clear();
    wantConnected_ = false;
    connected_ = encrypted_ = bonded_ = false;
    if (client_->isConnected())
    {
      client_->disconnect();
      delay(150);
    }
    return false;
  }

  characteristics_.clear();
  auto chars = service->getCharacteristics(true);
  if (chars.empty())
  {
    Serial.println("No characteristics under FEA6");
    wantConnected_ = false;
    connected_ = encrypted_ = bonded_ = false;
    if (client_->isConnected())
    {
      client_->disconnect();
      delay(150);
    }
    return false;
  }

  for (auto *c : chars)
  {
    if (c)
      characteristics_[uuidToStr(c->getUUID())] = c;
  }


  if (!setupNotifications())
  {
    Serial.println("setupNotifications failed");
    characteristics_.clear();
    wantConnected_ = false;
    connected_ = encrypted_ = bonded_ = false;
    if (client_->isConnected())
    {
      client_->disconnect();
      delay(150);
    }
    return false;
  }

  if (characteristics_.find(GoProBle::QUERY_REQ) == characteristics_.end() ||
      characteristics_.find(GoProBle::CMD_REQ) == characteristics_.end())
  {
    Serial.println("Required characteristics missing (72/76)");
    characteristics_.clear();
    wantConnected_ = false;
    connected_ = encrypted_ = bonded_ = false;
    if (client_->isConnected())
    {
      client_->disconnect();
      delay(150);
    }
    return false;
  }

  if (client_)
  {
    lastPeerAddr_ = std::string(client_->getPeerAddress().toString().c_str());
    if (lastPeerName_.empty())
      lastPeerName_ = getPeerName(lastPeerAddr_);
    if (!lastPeerName_.empty())
      rememberPeerName(lastPeerAddr_, lastPeerName_);
  }

  wantConnected_ = true;
  presetsQueried_ = false;
  lastUserModeShutterState_ = -1;
  lastStatusQuery_ = millis();
  lastSession5KeepAlive_ = millis();
  AppLog::printf("Connect OK  name=\"%s\"  Addr=%s\n",
                 lastPeerName_.empty() ? "-" : lastPeerName_.c_str(),
                 lastPeerAddr_.c_str());

  // Post-connect setup: always run after any successful connect path
  // (boot, scan, bonded, reconnect, auto-reconnect).
  queryHardwareInfo();
  delay(50);
  registerStatusUpdates();
  delay(50);
  registerSettingUpdates();
  delay(50);
  if (queryAvailablePresets())
    presetsQueried_ = true;
  delay(50);
  querySingleStatus(GoProProtocol::Status::CURRENT_PRESET_ID);

  return true;
}

bool Esp32CamBridge::connect()
{
  if (!device_)
  {
    Serial.println("No scan device – run scan() first");
    return false;
  }
  Serial.println("=== Connecting to GoPro (scan) ===");
  instance_ = this;

  if (client_)
  {
    if (client_->isConnected())
      client_->disconnect();
    NimBLEDevice::deleteClient(client_);
    client_ = nullptr;
  }
  client_ = NimBLEDevice::createClient();
  client_->setClientCallbacks(new BridgeClientCallbacks(), false);

  if (!client_->connect(device_))
  {
    Serial.println("*** Connect failed ***");
    return false;
  }
  return finishConnect();
}

bool Esp32CamBridge::connectBonded(int index)
{
  int n = NimBLEDevice::getNumBonds();
  if (index < 0 || index >= n)
  {
    Serial.printf("Invalid bond index %d (0 … %d)\n", index, n - 1);
    return false;
  }
  NimBLEAddress addr = NimBLEDevice::getBondedAddress(index);
  Serial.printf("=== Connecting bonded [%d] %s ===\n", index, addr.toString().c_str());
  instance_ = this;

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
    Serial.println("*** Connect (bonded) failed ***");
    return false;
  }
  return finishConnect();
}

int Esp32CamBridge::getNumBonds() const
{
  return NimBLEDevice::getNumBonds();
}

bool Esp32CamBridge::connectBondedTryAll()
{
  int n = NimBLEDevice::getNumBonds();
  if (n <= 0)
  {
    Serial.println("No bonds in store");
    return false;
  }
  Serial.printf("=== Bonded try all (%d) ===\n", n);
  for (int i = 0; i < n; i++)
  {
    if (connectBonded(i))
      return true;
  }
  Serial.println("No bond connect succeeded");
  return false;
}

bool Esp32CamBridge::connectAuto(uint32_t scanTimeoutMs)
{
  int nBonds = NimBLEDevice::getNumBonds();
  Serial.printf("=== Bonded devices (%d) ===\n", nBonds);
  for (int i = 0; i < nBonds; i++)
  {
    auto a = NimBLEDevice::getBondedAddress(i);
    std::string as = std::string(a.toString().c_str());
    Serial.printf("  [%d] %s \"%s\"\n", i, as.c_str(), getPeerName(as).c_str());
  }

  device_ = nullptr;
  NimBLEScan *sc = NimBLEDevice::getScan();
  sc->setScanCallbacks(new BridgeScanCallbacks(), false);
  sc->setActiveScan(true);
  sc->start(scanTimeoutMs > 3000 ? 2500 : scanTimeoutMs, false);
  uint32_t t0 = millis();
  while (!device_ && millis() - t0 < 2800)
    delay(30);
  sc->stop();

  if (device_)
  {
    std::string found = std::string(device_->getAddress().toString().c_str());
    for (int i = 0; i < nBonds; i++)
    {
      if (found == std::string(NimBLEDevice::getBondedAddress(i).toString().c_str()))
      {
        Serial.println("[Bridge] Scan match with bond – connect");
        return connect();
      }
    }
    Serial.println("[Bridge] Scan device not bonded – connect anyway");
    return connect();
  }

  for (int i = 0; i < nBonds; i++)
  {
    if (connectBonded(i))
      return true;
  }
  if (scan(scanTimeoutMs) && connect())
    return true;
  return false;
}

void Esp32CamBridge::disconnect()
{
  wantConnected_ = false;
  presetsQueried_ = false;
  lastSession5KeepAlive_ = 0;
  lastUserModeShutterState_ = -1;
  characteristics_.clear();
  msgAssembler_.reset();
  connected_ = encrypted_ = bonded_ = false;
  if (client_ && client_->isConnected())
  {
    client_->disconnect();
    delay(50);
  }
}

void Esp32CamBridge::update()
{
  if (wantConnected_ && !connected_)
  {
    if (millis() - lastReconnectAttempt_ >= RECONNECT_INTERVAL_MS)
    {
      lastReconnectAttempt_ = millis();
      Serial.println(">>> Auto-reconnect attempt...");
      bool ok = false;
      int n = NimBLEDevice::getNumBonds();
      for (int i = 0; i < n && !ok; i++)
        ok = connectBonded(i);
      if (!ok && device_)
        ok = connect();
      if (!ok && scan(3000))
        ok = connect();
    }
    return;
  }
  if (!connected_)
    return;

  if (!cam_.isLegacyApi())
    return;

  if ( millis() - lastSession5KeepAlive_ >= SESSION5_KEEP_ALIVE_INTERVAL_MS)
  {
    lastSession5KeepAlive_ = millis();
    // HERO5 Session BLE keep-alive
    sendSession5KeepAlive();
  }
}

bool Esp32CamBridge::setupNotifications()
{
 
  for (auto &kv : characteristics_)
  {
    NimBLERemoteCharacteristic *characteristic = kv.second;
    if (characteristic && characteristic->canNotify())
    {
      if (characteristic->subscribe(true, bridgeNotifyCallback, true)){
        
        Serial.printf("Subscribe to: %s\n", characteristic->getUUID().toString().c_str());
     
      }
    
    }
  }
  
  return n > 0;
}


/*bool Esp32CamBridge::setupNotifications()
{
  static const char* const kNotifyUuids[] = {
    GoProBle::CMD_RSP,       // b5f9…0073 – Command Response
    GoProBle::SETTINGS_RSP,  // b5f9…0075 – Settings Response
    GoProBle::QUERY_RSP,     // b5f9…0077 – Query Response
  };

  int n = 0;
  for (const char* uuid : kNotifyUuids)
  {
    auto it = characteristics_.find(uuid);
    if (it == characteristics_.end() || !it->second)
    {
      Serial.printf("Notify char missing: %s\n", uuid);
      continue;
    }

    NimBLERemoteCharacteristic* c = it->second;
    if (!c->canNotify())
    {
      Serial.printf("Notify not supported: %s\n", uuid);
      continue;
    }

    if (c->subscribe(true, bridgeNotifyCallback, true))
      n++;
    else
      Serial.printf("Subscribe failed: %s\n", uuid);
  }

  Serial.printf("Notifications: %d/%u subscribed\n",
                n, (unsigned)(sizeof(kNotifyUuids) / sizeof(kNotifyUuids[0])));

  // Alle drei Response-Chars brauchen wir für Command/Settings/Query
  return n == (int)(sizeof(kNotifyUuids) / sizeof(kNotifyUuids[0]));
} */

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
  }else{
    SerialDebug.printf("  currentPresetId [%u] presetId=%u\n",  currentPresetId, presetId);
  }

  const size_t n = cam_.buildLoadPreset(presetId, cmdBuf_);
  if (!n)
  {
    return false;
  }

  SerialDebug.printf("Load preset [%u] id=%lu\n",  index, static_cast<unsigned long>(presetId));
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
    AppLog::printf("  Modell : %s (nr %u)\n",  cam_.getModelName().c_str(), cam_.getModelNumber());
    AppLog::printf("  FW     : %s\n", cam_.getFirmwareVersion().c_str());
    AppLog::printf("  Serial : %s\n", cam_.getSerialNumber().c_str());
    if (!lastPeerAddr_.empty())
    {
      rememberPeerName(lastPeerAddr_, cam_.getModelName());
      lastPeerName_ = cam_.getModelName();
    }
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
  return true;
}

bool Esp32CamBridge::applyUserModeShutter(bool active)
{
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
    AppLog::printf("  [%d] %s \"%s\"\n", i, as.c_str(), getPeerName(as).c_str());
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

 
