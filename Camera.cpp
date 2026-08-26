/**
 * Camera.cpp – GoPro BLE Client (FEA6 / Open GoPro)
 *
 * Öffentliche API: begin, scan, connect*, shutter, query*, Bonds, RC-Shutter
 * Privat: GATT-Discovery, Notify-Handling, NVS-Namen, Auto-Reconnect
 */

#include <Arduino.h>
#include "Camera.h"
#include "config.h"
#include "AppLog.h"
#include <Preferences.h>
#include <vector>
#include <algorithm>

static Preferences namePrefs;

Camera* Camera::instance = nullptr;

// ============================================================
//  NimBLE Client Callbacks (Connect / Disconnect / Auth)
// ============================================================
class CameraClientCallbacks : public NimBLEClientCallbacks {
public:
  void onConnect(NimBLEClient* pClient) override {
    if (Camera::instance) {
      Camera::instance->connected = true;
      Serial.println(">>> onConnect");
    }
  }

  void onDisconnect(NimBLEClient* pClient, int reason) override {
    if (Camera::instance) {
      Camera::instance->connected = false;
      Camera::instance->encrypted = false;
      Camera::instance->bonded = false;
      Camera::instance->characteristics.clear();
      Serial.printf(">>> onDisconnect (reason %d) – Auto-Reconnect aktiv\n", reason);
    }
  }

  void onPassKeyEntry(NimBLEConnInfo& connInfo) override {
    Serial.println(">>> onPassKeyEntry");
  }

  void onConfirmPasskey(NimBLEConnInfo& connInfo, uint32_t pass_key) override {
    Serial.printf(">>> Confirm Passkey: %u\n", pass_key);
    NimBLEDevice::injectConfirmPasskey(connInfo, true);
  }

  void onAuthenticationComplete(NimBLEConnInfo& connInfo) override {
    if (!Camera::instance) return;

    Camera::instance->encrypted = connInfo.isEncrypted();
    Camera::instance->bonded = connInfo.isBonded();

    Serial.println(">>> Authentication Complete");
    Serial.printf("Encrypted : %s\n", Camera::instance->encrypted ? "JA" : "NEIN");
    Serial.printf("Bonded    : %s\n", Camera::instance->bonded ? "JA" : "NEIN");
  }
};

// ============================================================
//  Open GoPro Message-Assembler (Multi-Packet)
//  https://gopro.github.io/OpenGoPro/docs/ble/protocol/data_protocol
// ============================================================
bool Camera::MsgAssembler::feed(const uint8_t* pkt, size_t pktLen,
                                uint8_t* out, size_t& outLen) {
  outLen = 0;
  if (!pkt || pktLen == 0 || !out) return false;

  const uint8_t b0 = pkt[0];

  // ---- Continuation: Bit7 = 1 ----
  if (b0 & 0x80) {
    if (!assembling) {
      if (Camera::instance && Camera::instance->isDebug()) Serial.println("[Asm] Continuation ohne Start – verworfen");
      return false;
    }
    const size_t chunk = pktLen - 1;
    if (got + chunk > kMax) {
      if (Camera::instance && Camera::instance->isDebug()) Serial.println("[Asm] Buffer Overflow");
      reset();
      return false;
    }
    memcpy(buf + got, pkt + 1, chunk);
    got += chunk;
  }
  // ---- Start-Paket: Bit7 = 0 ----
  else {
    const uint8_t hdrType = (b0 >> 5) & 0x03;  // Bits 6–5
    size_t hdrLen = 0;

    if (hdrType == 0x00) {
      // General (5-bit): Länge in Bits 4–0
      expected = b0 & 0x1F;
      hdrLen = 1;
    } else if (hdrType == 0x01) {
      // Extended (13-bit): (b0 & 0x1F)<<8 | b1
      if (pktLen < 2) return false;
      expected = (static_cast<size_t>(b0 & 0x1F) << 8) | pkt[1];
      hdrLen = 2;
    } else if (hdrType == 0x02) {
      // Extended (16-bit, nur RX): b1<<8 | b2
      if (pktLen < 3) return false;
      expected = (static_cast<size_t>(pkt[1]) << 8) | pkt[2];
      hdrLen = 3;
    } else {
      if (Camera::instance && Camera::instance->isDebug()) Serial.println("[Asm] Unbekannter Header-Typ");
      reset();
      return false;
    }

    if (expected > kMax) {
      if (Camera::instance && Camera::instance->isDebug()) Serial.printf("[Asm] Message zu groß (%u)\n", (unsigned)expected);
      reset();
      return false;
    }

    assembling = true;
    got = 0;
    const size_t chunk = pktLen - hdrLen;
    if (chunk > kMax) {
      reset();
      return false;
    }
    memcpy(buf, pkt + hdrLen, chunk);
    got = chunk;
  }

  // ---- Vollständig? ----
  if (assembling && got >= expected) {
    // Legacy-Format für bestehende Parser: [len-byte][message…]
    // len-byte: 5-bit-kompatibel wenn möglich, sonst 0xFF (Parser nutzt outLen)
    out[0] = (expected <= 0x1F) ? static_cast<uint8_t>(expected & 0x1F)
                                : static_cast<uint8_t>(0xFF);
    memcpy(out + 1, buf, expected);
    outLen = expected + 1;
    reset();
    return true;
  }
  return false;
}

// ============================================================
//  Notify Callback
// ============================================================
void cameraNotifyCallback(NimBLERemoteCharacteristic* characteristic, uint8_t* data, size_t length, bool isNotify) {
  if (!Camera::instance) return;

  if (Camera::instance->isDebug()) {
    Serial.print("\n[BLE NOTIFY] ");
    Serial.print(characteristic->getUUID().toString().c_str());
    Serial.printf("  LEN=%d\n", length);
    Serial.print("HEX: ");
    for (size_t i = 0; i < length; i++) {
      if (data[i] < 0x10) Serial.print("0");
      Serial.print(data[i], HEX);
      Serial.print(" ");
    }
    Serial.println();
  }

  uint8_t msg[Camera::MsgAssembler::kMax + 1];
  size_t  msgLen = 0;

  // Query Response (GP-0077)
  if (characteristic->getUUID().equals(NimBLEUUID(GoProBle::QUERY_RSP))) {
    if (Camera::instance->queryAssembler.feed(data, length, msg, msgLen)) {
      Camera::instance->parseQueryResponse(msg, msgLen);
    }
    return;
  }

  // Command Response (GP-0073)
  if (characteristic->getUUID().equals(NimBLEUUID(GoProBle::CMD_RSP))) {
    if (Camera::instance->cmdAssembler.feed(data, length, msg, msgLen)) {
      Camera::instance->handleCommandResponse(msg, msgLen);
    }
    return;
  }

  // Settings Response (GP-0075)
  if (characteristic->getUUID().equals(NimBLEUUID(GoProBle::SETTINGS_RSP))) {
    if (Camera::instance->settingAssembler.feed(data, length, msg, msgLen)) {
      Camera::instance->handleSettingResponse(msg, msgLen);
    }
    return;
  }
}

void Camera::handleCommandResponse(uint8_t* data, size_t length) {
  // Analog zu parseQueryResponse: Flags setzen und Payload auswerten
  if (!data || length < 3) return;

  lastCmdId     = data[1];
  lastCmdStatus = data[2];
  cmdResponseReceived = true;

  if (debugEnabled) Serial.printf("→ Cmd Response: ID=0x%02X  Status=0x%02X (%s) len=%u\n",
                lastCmdId,
                lastCmdStatus,
                lastCmdStatus == 0x00 ? "SUCCESS" : "ERROR",
                (unsigned)length);

  if (lastCmdStatus != 0x00) return;

  // Get Hardware Info (0x3C): [len][0x3C][status][fields…]
  if (lastCmdId == 0x3C && length >= 4) {
    size_t i = 3;

    auto readField = [&](std::string& out) -> bool {
      if (i >= length) return false;
      uint8_t len = data[i++];
      if (len > 64 || i + len > length) return false;
      out.assign(reinterpret_cast<const char*>(data + i), len);
      i += len;
      return true;
    };

    uint8_t mnLen = data[i++];
    if (mnLen > 16 || i + mnLen > length) return;
    if (mnLen >= 1) modelNumber = data[i];
    i += mnLen;

    if (!readField(modelName)) return;
    std::string deprecated;
    readField(deprecated);
    readField(firmwareVersion);
    readField(serialNumber);

    if (!modelName.empty() && !lastPeerAddr.empty()) {
      rememberPeerName(lastPeerAddr, modelName);
      lastPeerName = modelName;
    }

    if (debugEnabled) Serial.printf("  → Modell : %s (nr %u)\n", modelName.c_str(), modelNumber);
    if (debugEnabled) Serial.printf("  → FW     : %s\n", firmwareVersion.c_str());
    if (debugEnabled) Serial.printf("  → Serial : %s\n", serialNumber.c_str());
  }
}


void Camera::handleSettingResponse(uint8_t* data, size_t length) {
  // GP-0075 Settings Response – Legacy [len][settingId][status][…]
  if (!data || length < 3) return;
  lastSettingId     = data[1];
  lastSettingStatus = data[2];
  settingResponseReceived = true;
  if (debugEnabled) {
    Serial.printf("→ Setting Response: ID=0x%02X Status=0x%02X (%s)\n",
                  lastSettingId,
                  lastSettingStatus,
                  lastSettingStatus == 0x00 ? "SUCCESS" : "ERROR");
  }
}

// ============================================================
//  Camera Implementierung
// ============================================================
Camera::Camera() {
  instance = this;
}

Camera::~Camera() {
  disconnect();
  if (device) {
    delete device;
    device = nullptr;
  }
  if (instance == this) instance = nullptr;
}

bool Camera::begin() {
  instance = this;
  NimBLEDevice::init("");
  NimBLEDevice::setSecurityAuth(true, true, true);
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);
  loadNameStore();
  AppLog::println("[Camera] NimBLE initialisiert");
  return true;
}

void Camera::loadNameStore() {
  peerNames.clear();
  if (!namePrefs.begin("gopro_names", true)) return;
  // Keys = Adresse, Value = Name (max. Einträge über gespeicherte Bond-Liste)
  int n = NimBLEDevice::getNumBonds();
  for (int i = 0; i < n; i++) {
    std::string addr = std::string(NimBLEDevice::getBondedAddress(i).toString().c_str());
    String key = String(addr.c_str());
    key.replace(":", "");
    if (namePrefs.isKey(key.c_str())) {
      String nm = namePrefs.getString(key.c_str(), "");
      if (nm.length()) peerNames[addr] = std::string(nm.c_str());
    }
  }
  namePrefs.end();
}

void Camera::saveNameStore() {
  if (!namePrefs.begin("gopro_names", false)) return;
  for (auto& p : peerNames) {
    String key = String(p.first.c_str());
    key.replace(":", "");
    namePrefs.putString(key.c_str(), p.second.c_str());
  }
  namePrefs.end();
}

void Camera::rememberPeerName(const std::string& addr, const std::string& name) {
  if (addr.empty() || name.empty()) return;
  peerNames[addr] = name;
  lastPeerAddr = addr;
  lastPeerName = name;
  saveNameStore();
}

std::string Camera::getPeerName(const std::string& addr) const {
  auto it = peerNames.find(addr);
  if (it != peerNames.end()) return it->second;
  return "";
}

bool Camera::connectAuto(uint32_t scanTimeoutMs) {
  printBonds();

  const int numBonds = NimBLEDevice::getNumBonds();

  // 1–3) Kurzer Scan → Schnittmenge mit Bonds (RSSI absteigend) → verbinden
  if (numBonds > 0) {
    const uint32_t shortMs = 2500;
    Serial.printf("[Camera] Kurz-Scan %lu ms, Abgleich mit %d Bond(s)…\n",
                  (unsigned long)shortMs, numBonds);

    NimBLEScan* pScan = NimBLEDevice::getScan();
    pScan->stop();
    pScan->clearResults();
    pScan->setActiveScan(true);
    pScan->setInterval(45);
    pScan->setWindow(45);
    pScan->setDuplicateFilter(false);

    NimBLEScanResults results = pScan->getResults(shortMs, false);

    struct Hit {
      int index;
      int rssi;
      std::string addr;
    };
    std::vector<Hit> hits;

    for (int i = 0; i < results.getCount(); i++) {
      const NimBLEAdvertisedDevice* dev = results.getDevice(i);
      const std::string advAddr(dev->getAddress().toString().c_str());

      for (int b = 0; b < numBonds; b++) {
        const std::string bondAddr(
            NimBLEDevice::getBondedAddress(b).toString().c_str());
        if (advAddr == bondAddr) {
          // stärkstes RSSI pro Bond-Index behalten
          bool found = false;
          for (auto& h : hits) {
            if (h.index == b) {
              if (dev->getRSSI() > h.rssi) h.rssi = dev->getRSSI();
              found = true;
              break;
            }
          }
          if (!found) {
            hits.push_back({b, dev->getRSSI(), advAddr});
          }
          break;
        }
      }
    }
    pScan->clearResults();

    std::sort(hits.begin(), hits.end(),
              [](const Hit& a, const Hit& b) { return a.rssi > b.rssi; });

    Serial.printf("[Camera] %u Bond(s) in Reichweite\n", (unsigned)hits.size());
    for (const auto& h : hits) {
      Serial.printf("[Camera] Versuche Bond [%d] %s RSSI %d\n",
                    h.index, h.addr.c_str(), h.rssi);
      if (connectBonded(h.index)) {
        Serial.printf("[Camera] >>> GoPro über Bond [%d] (Scan-Match)\n", h.index);
        return true;
      }
      delay(200);
    }

    // 5) Kein Scan-Match (oder Connect fail) → alle Bonds der Reihe nach
    Serial.println("[Camera] Scan-Match erfolglos → alle Bonds…");
    for (int i = 0; i < numBonds; i++) {
      Serial.printf("[Camera] Bond [%d]…\n", i);
      if (connectBonded(i)) {
        Serial.printf("[Camera] >>> GoPro über Bond [%d] verbunden\n", i);
        return true;
      }
      delay(200);
    }
    Serial.println("[Camera] Alle Bonds fehlgeschlagen → Fallback Scan");
  } else {
    Serial.println("[Camera] Keine Bonds → Scan starten");
  }

  // Neues Gerät / kein Bond
  if (!scan(scanTimeoutMs)) {
    Serial.println("[Camera] Scan fehlgeschlagen – keine GoPro gefunden");
    return false;
  }

  if (!connect()) {
    Serial.println("[Camera] Connect fehlgeschlagen");
    return false;
  }

  Serial.println("[Camera] >>> GoPro über Scan verbunden");
  return true;
}

std::string Camera::uuidToStr(const NimBLEUUID& uuid) {
  return std::string(uuid.toString().c_str());
}

bool Camera::waitForFlag(volatile bool& flag, uint32_t timeoutMs) {
  uint32_t start = millis();
  while (!flag) {
    if (millis() - start > timeoutMs) return false;
    delay(10);
  }
  return true;
}

bool Camera::waitForCommandResponse(uint32_t timeoutMs) {
  cmdResponseReceived = false;
  lastCmdStatus = 0xFF;

  uint32_t start = millis();
  while (!cmdResponseReceived) {
    if (millis() - start > timeoutMs) {
      Serial.println("!!! Timeout: Keine Command-Antwort");
      return false;
    }
    delay(10);
  }
  return (lastCmdStatus == 0x00);
}

void Camera::parseQueryResponse(uint8_t* data, size_t length) {
  if (length < 3) {
    if (debugEnabled) Serial.println("Query Response zu kurz");
    return;
  }

  uint8_t queryId = data[1];
  uint8_t status  = data[2];

  if (debugEnabled) Serial.printf("Query ID: 0x%02X  Status: 0x%02X (%s)\n",
                queryId, status, status == 0x00 ? "SUCCESS" : "ERROR");

  if (status != 0x00) return;

  if (queryId == 0x12) settingsQueryReceived = true;

  size_t i = 3;
  while (i + 1 < length) {
    uint8_t statusId = data[i++];
    uint8_t valueLen = data[i++];

    if (i + valueLen > length) {
      if (debugEnabled) Serial.println("Ungültige Value-Länge");
      break;
    }

    switch (statusId) {
      case 0x46:  // Battery Percentage
        if (valueLen == 1) {
          batteryPercent = data[i];
          if (debugEnabled) Serial.printf("  → Battery: %d %%\n", batteryPercent);
        }
        break;


      case 0x0A:  // Encoding Active
        if (valueLen == 1) {
          encodingActive = (data[i] != 0);
          if (debugEnabled) Serial.printf("  → Encoding: %s\n", encodingActive ? "JA" : "NEIN");
        }
        break;

      case 0x0D: {  // Encoding Duration (Sekunden)
        uint32_t v = 0;
        if (valueLen == 4) {
          v = (uint32_t)data[i] << 24 | (uint32_t)data[i+1] << 16 |
              (uint32_t)data[i+2] << 8 | (uint32_t)data[i+3];
        } else if (valueLen == 2) {
          v = (uint32_t)data[i] << 8 | data[i+1];
        } else if (valueLen == 1) {
          v = data[i];
        }
        encodingDurationSeconds = v;
        if (debugEnabled) Serial.printf("  → Encoding Duration: %u s\n", encodingDurationSeconds);
        break;
      }

      case 0x36: {  // Status 54: SD remaining (KB)
        // Roh-Bytes immer loggen (Debug SD)
        Serial.printf("  → SD rem raw len=%u HEX:", valueLen);
        for (uint8_t j = 0; j < valueLen && j < 8; j++)
          Serial.printf(" %02X", data[i + j]);
        Serial.println();

        uint32_t be = 0, le = 0;
        for (uint8_t j = 0; j < valueLen && j < 4; j++) {
          be = (be << 8) | data[i + j];
          le |= (uint32_t)data[i + j] << (8 * j);
        }
        // Hero11: oft 4-Byte BE; falls 0 → LE versuchen
        sdRemaining = (be != 0) ? be : le;
        Serial.printf("  → SD remaining: %lu KB (%lu MB) be=%lu le=%lu\n",
                      (unsigned long)sdRemaining, (unsigned long)(sdRemaining / 1024),
                      (unsigned long)be, (unsigned long)le);
        break;
      }

      case 0x75: {  // Status 117: SD capacity (KB)
        Serial.printf("  → SD cap raw len=%u HEX:", valueLen);
        for (uint8_t j = 0; j < valueLen && j < 8; j++)
          Serial.printf(" %02X", data[i + j]);
        Serial.println();

        uint32_t be = 0, le = 0;
        for (uint8_t j = 0; j < valueLen && j < 4; j++) {
          be = (be << 8) | data[i + j];
          le |= (uint32_t)data[i + j] << (8 * j);
        }
        sdCapacity = (be != 0) ? be : le;
        Serial.printf("  → SD capacity: %lu KB (%lu MB)\n",
                      (unsigned long)sdCapacity, (unsigned long)(sdCapacity / 1024));
        break;
      }

      case 0x22:  // legacy / alternate
      case 0x23:  // Status 35: Remaining Video Time (Sekunden)
        if (valueLen == 4) {
          remainingVideoSeconds = (uint32_t)data[i] << 24 |
                                  (uint32_t)data[i + 1] << 16 |
                                  (uint32_t)data[i + 2] << 8 |
                                  (uint32_t)data[i + 3];
          if (debugEnabled) Serial.printf("  → Remaining Video Time: %u s\n", remainingVideoSeconds);
        }
        break;


      case 0x02:
        if (valueLen >= 1) {
          if (queryId == 0x12) {
            // Setting 2: Video Resolution
            videoResolution = data[i];
            if (debugEnabled) Serial.printf("  → Resolution ID: %u (%s)\n",
                          videoResolution, videoResolutionLabel());
          } else {
            // Status 2: Internal Battery Bars
            batteryBars = data[i];
            if (debugEnabled) Serial.printf("  → Battery Bars: %u\n", batteryBars);
          }
        }
        break;

      case 0x03:
        if (valueLen >= 1 && queryId == 0x12) {
          framesPerSecond = data[i];
          if (debugEnabled) Serial.printf("  → FPS ID: %u (%s)\n",
                        framesPerSecond, framesPerSecondLabel());
        }
        break;

      case 0x08:  // Status 8: System Busy
        if (valueLen == 1) {
          systemBusy = (data[i] != 0);
          if (debugEnabled) Serial.printf("  → System Busy: %s\n", systemBusy ? "JA" : "NEIN");
        }
        break;
      default:
        if (debugEnabled) Serial.printf("  → Status ID 0x%02X (Len %d): ", statusId, valueLen);
        for (uint8_t j = 0; j < valueLen; j++) {
          Serial.printf("%02X ", data[i + j]);
        }
        Serial.println();
        break;
    }

    i += valueLen;
  }
}

// Gemeinsamer Teil nach erfolgreichem client->connect()
bool Camera::finishConnect() {
  if (!client) {
    Serial.println("finishConnect: kein Client");
    return false;
  }

  if (!waitForFlag(connected, 3000)) {
    Serial.println("Timeout: onConnect");
    return false;
  }
  Serial.println("*** Verbunden ***");

  Serial.println("Starte Security...");
  client->secureConnection();

  if (!waitForFlag(encrypted, 8000)) {
    Serial.println("!!! Timeout: Encryption nicht erreicht");
  } else {
    Serial.println("*** Security OK ***");
  }

  // Nach Encryption kurz warten + Services neu laden (sonst oft FEA6 „fehlt“)
  delay(200);
  client->getServices(true);

  NimBLERemoteService* service = nullptr;
  for (int attempt = 0; attempt < 5 && !service; attempt++) {
    service = client->getService(goproUUID);
    if (!service) {
      Serial.printf("FEA6 noch nicht da, Retry %d/5...\n", attempt + 1);
      delay(150);
      client->getServices(true);
    }
  }

  if (!service) {
    Serial.println("FEA6 Service nicht gefunden – Disconnect");
    characteristics.clear();
    if (client->isConnected()) client->disconnect();
    connected = encrypted = bonded = false;
    return false;
  }

  characteristics.clear();
  auto chars = service->getCharacteristics(true);
  if (chars.empty()) {
    Serial.println("Keine Characteristics unter FEA6 – Disconnect");
    if (client->isConnected()) client->disconnect();
    connected = encrypted = bonded = false;
    return false;
  }

  for (auto* characteristic : chars) {
    if (characteristic) {
      characteristics[uuidToStr(characteristic->getUUID())] = characteristic;
    }
  }

  Serial.printf("FEA6: %u Characteristics geladen\n", (unsigned)characteristics.size());

  if (!setupNotifications()) {
    Serial.println("setupNotifications fehlgeschlagen");
    characteristics.clear();
    if (client->isConnected()) client->disconnect();
    connected = encrypted = bonded = false;
    return false;
  }

  // Pflicht-Chars prüfen
  if (characteristics.find(GoProBle::QUERY_REQ) == characteristics.end() ||
      characteristics.find(GoProBle::CMD_REQ) == characteristics.end()) {
    Serial.println("Wichtige Characteristics fehlen (72/76) – Disconnect");
    characteristics.clear();
    if (client->isConnected()) client->disconnect();
    connected = encrypted = bonded = false;
    return false;
  }

  // Namen vom Peer übernehmen (falls vorhanden)
  if (client) {
    std::string a = std::string(client->getPeerAddress().toString().c_str());
    lastPeerAddr = a;
    if (lastPeerName.empty()) lastPeerName = getPeerName(a);
    // NimBLE liefert selten einen GAP-Namen hier; Scan-Name behalten
    if (!lastPeerName.empty()) rememberPeerName(a, lastPeerName);
  }

  wantConnected = true;
  lastStatusQuery = millis();  // nicht sofort bombardieren
  AppLog::printf("Connect OK  Name=\"%s\"  Addr=%s\n",
                 lastPeerName.empty() ? "-" : lastPeerName.c_str(),
                 lastPeerAddr.c_str());

  // Einmalig nach Connect: Modell / FW / Serial
  queryHardwareInfo();

  return true;
}

bool Camera::scan(uint32_t timeoutMs) {
  AppLog::println("Scanning...");

  NimBLEScan* scan = NimBLEDevice::getScan();
  scan->stop();
  scan->clearResults();
  scan->setActiveScan(true);
  scan->setInterval(45);
  scan->setWindow(45);
  scan->setDuplicateFilter(false);

  NimBLEScanResults results = scan->getResults(timeoutMs, false);
  AppLog::printf("Gefundene Geräte: %d\n", results.getCount());

  const NimBLEAdvertisedDevice* best = nullptr;
  int bestRssi = -999;

  for (int i = 0; i < results.getCount(); i++) {
    const NimBLEAdvertisedDevice* nimdevice = results.getDevice(i);
    std::string name = nimdevice->getName();
    std::string addr = std::string(nimdevice->getAddress().toString().c_str());

    bool hasFea6 = nimdevice->haveServiceUUID() && nimdevice->isAdvertisingService(goproUUID);
    AppLog::printf("[%d] %s  \"%s\"  RSSI %d  FEA6=%s\n",
                   i, addr.c_str(),
                   name.empty() ? "-" : name.c_str(),
                   nimdevice->getRSSI(),
                   hasFea6 ? "ja" : "nein");

    if (!name.empty()) rememberPeerName(addr, name);

    bool isGoPro = hasFea6;
    if (!name.empty() && (name.rfind("GoPro", 0) == 0 || name.rfind("gopro", 0) == 0)) {
      isGoPro = true;
    }

    if (isGoPro && nimdevice->getRSSI() > bestRssi) {
      best = nimdevice;
      bestRssi = nimdevice->getRSSI();
    }
  }

  if (best) {
    std::string name = best->getName();
    std::string addr = std::string(best->getAddress().toString().c_str());
    if (name.empty()) name = getPeerName(addr);
    if (name.empty()) name = "GoPro";
    rememberPeerName(addr, name);

    AppLog::println("*** GoPro gefunden! ***");
    AppLog::printf("  Name : %s\n", name.c_str());
    AppLog::printf("  Addr : %s\n", addr.c_str());
    AppLog::printf("  RSSI : %d\n", best->getRSSI());
    AppLog::printf("  FEA6 : %s\n",
                   (best->haveServiceUUID() && best->isAdvertisingService(goproUUID)) ? "ja" : "nein (Name-Match)");

    if (device) delete device;
    device = new NimBLEAdvertisedDevice(*best);
    scan->clearResults();
    return true;
  }

  scan->clearResults();
  AppLog::println("Keine GoPro gefunden.");
  AppLog::println("Tipp: Kamera an, BLE/Pairing, nah am ESP.");
  return false;
}

bool Camera::connect() {
  if (!device) {
    Serial.println("Kein Gerät – zuerst scan() aufrufen");
    return false;
  }

  instance = this;

  if (client) {
    if (client->isConnected()) client->disconnect();
    NimBLEDevice::deleteClient(client);
    client = nullptr;
  }

  client = NimBLEDevice::createClient();
  client->setClientCallbacks(new CameraClientCallbacks(), false);

  Serial.println("=== Verbinde mit GoPro (Scan) ===");
  if (!client->connect(device)) {
    Serial.println("*** Connect fehlgeschlagen ***");
    return false;
  }

  return finishConnect();
}

bool Camera::connectBonded(int index) {
  int numBonds = NimBLEDevice::getNumBonds();
  if (numBonds == 0) {
    Serial.println("Keine bonded Devices vorhanden");
    return false;
  }

  if (index < 0 || index >= numBonds) {
    Serial.printf("Ungültiger Bond-Index %d (0 … %d)\n", index, numBonds - 1);
    return false;
  }

  NimBLEAddress addr = NimBLEDevice::getBondedAddress(index);
  Serial.printf("=== Verbinde mit bonded Device [%d] %s ===\n",
                index, addr.toString().c_str());

  instance = this;

  if (client) {
    if (client->isConnected()) client->disconnect();
    NimBLEDevice::deleteClient(client);
    client = nullptr;
  }

  client = NimBLEDevice::createClient();
  client->setClientCallbacks(new CameraClientCallbacks(), false);

  if (!client->connect(addr)) {
    Serial.println("*** Connect (bonded) fehlgeschlagen ***");
    return false;
  }

  return finishConnect();
}

void Camera::disconnect() {
  wantConnected = false;
  if (client && client->isConnected()) {
    client->disconnect();
  }
  connected = encrypted = bonded = false;
  characteristics.clear();
  cmdAssembler.reset();
  queryAssembler.reset();
  settingAssembler.reset();
}

// ============================================================
//  Non-blocking Update: Auto-Reconnect + Status-Query
// ============================================================
void Camera::update() {
  // Auto-Reconnect
  if (wantConnected && !connected) {
    if (millis() - lastReconnectAttempt >= RECONNECT_INTERVAL_MS) {
      lastReconnectAttempt = millis();
      Serial.println(">>> Auto-Reconnect Versuch...");

      bool ok = false;
      int n = NimBLEDevice::getNumBonds();
      for (int i = 0; i < n && !ok; i++) {
        ok = connectBonded(i);
      }
      if (!ok && device) {
        ok = connect();
      }
      if (!ok) {
        // letzter Versuch: kurzer Scan
        if (scan(3000)) {
          connect();
        }
      }
    }
    return;  // während Disconnect keine Status-Query
  }

  // Periodische Status-Abfrage nur bei gültiger GATT-Map
  if (connected && encrypted && !characteristics.empty()) {
    if (millis() - lastStatusQuery >= STATUS_QUERY_INTERVAL_MS) {
      lastStatusQuery = millis();
      queryStatus();
      querySettings();
    }
  }
}

void Camera::printBonds() {
  int num = NimBLEDevice::getNumBonds();
  AppLog::printf("\n=== Bonded Devices (%d) ===\n", num);

  for (int i = 0; i < num; i++) {
    NimBLEAddress addr = NimBLEDevice::getBondedAddress(i);
    std::string a = std::string(addr.toString().c_str());
    std::string nm = getPeerName(a);
    if (nm.empty()) nm = "-";
    AppLog::printf("  [%d] %s  \"%s\"  type=%u\n",
                   i, a.c_str(), nm.c_str(), addr.getType());
  }
  AppLog::println("===========================");
}

bool Camera::deleteAllBonds() {
  Serial.println("Lösche alle Bonds...");

  // Verbindung trennen, Auto-Reconnect stoppen
  wantConnected = false;
  if (client && client->isConnected()) {
    client->disconnect();
  }
  connected = encrypted = bonded = false;
  characteristics.clear();

  bool ok = NimBLEDevice::deleteAllBonds();
  Serial.println(ok ? ">>> Alle Bonds gelöscht" : ">>> deleteAllBonds fehlgeschlagen");
  printBonds();
  return ok;
}

bool Camera::deleteBond(int index) {
  int num = NimBLEDevice::getNumBonds();
  if (index < 0 || index >= num) {
    Serial.printf("Ungültiger Bond-Index %d\n", index);
    return false;
  }

  NimBLEAddress addr = NimBLEDevice::getBondedAddress(index);
  Serial.printf("Lösche Bond [%d] %s\n", index, addr.toString().c_str());

  // Wenn gerade mit genau diesem Device verbunden → trennen
  if (client && client->isConnected()) {
    NimBLEAddress peer = client->getPeerAddress();
    if (peer == addr) {
      Serial.println("Aktives Device – Disconnect...");
      wantConnected = false;
      client->disconnect();
      connected = encrypted = bonded = false;
      characteristics.clear();
    }
  }

  bool ok = NimBLEDevice::deleteBond(addr);
  Serial.println(ok ? ">>> Bond gelöscht" : ">>> deleteBond fehlgeschlagen");
  printBonds();
  return ok;
}

bool Camera::setupNotifications() {
  for (auto& pair : characteristics) {
    auto* c = pair.second;
    if (c->canNotify()) {
      if (c->subscribe(true, cameraNotifyCallback, true)) {
        if (debugEnabled) {
          Serial.print("Notify OK: ");
          Serial.println(pair.first.c_str());
        }
      } else {
        Serial.print("Notify FAILED: ");
        Serial.println(pair.first.c_str());
      }
    }
  }
  return true;
}

bool Camera::sendCommand(const uint8_t* data, size_t len) {
  if (!connected || !client || !client->isConnected()) {
    Serial.println("sendCommand: nicht verbunden");
    return false;
  }

  auto it = characteristics.find(GoProBle::CMD_REQ);
  if (it == characteristics.end() || !it->second) {
    Serial.println("Command Characteristic (72) nicht gefunden!");
    return false;
  }

  cmdResponseReceived = false;
  lastCmdStatus = 0xFF;

  // false = kein ATT-Response nötig; Antwort kommt per Notify GP-0073
  if (!it->second->writeValue(data, len, false)) {
    Serial.println("WRITE FAILED");
    return false;
  }

  return waitForCommandResponse(3000);
}

bool Camera::applyRcShutter(uint16_t rcValue) {
  lastRcValue = rcValue;

  int8_t state = -1;
  if (rcValue >= MSP_RC_HIGH_THRESHOLD) {
    state = 1;
  } else if (rcValue <= MSP_RC_LOW_THRESHOLD) {
    state = 0;
  } else {
    return false;  // MID → Hysterese, ignorieren
  }

  if (state == lastRcShutterState) return false;
  lastRcShutterState = state;

  if (!connected) {
    Serial.printf("[RC] CH%u=%u → %s (keine Kamera)\n",
                  MSP_RC_SHUTTER_CH, rcValue, state ? "REC ON" : "REC OFF");
    return false;
  }

  Serial.printf("[RC] CH%u=%u → Shutter %s\n",
                MSP_RC_SHUTTER_CH, rcValue, state ? "ON" : "OFF");
  return shutter(state == 1);
}

bool Camera::shutter(bool on) {
  uint8_t data[4];

  if (on) {
    data[0] = 0x03;
    data[1] = 0x01;
    data[2] = 0x01;
    data[3] = 0x01;
  } else {
    data[0] = 0x03;
    data[1] = 0x01;
    data[2] = 0x01;
    data[3] = 0x00;
  }

  Serial.printf("\n=== SHUTTER %s ===\n", on ? "ON" : "OFF");
  bool ok = sendCommand(data, sizeof(data));
  Serial.println(ok ? ">>> Shutter SUCCESS" : ">>> Shutter FAILED");
  return ok;
}


const char* Camera::videoResolutionLabel() const {
  // Open GoPro Setting 2 – gängige Optionen (nicht vollständig)
  switch (videoResolution) {
    case 1:  return "4K";
    case 4:  return "2.7K";
    case 6:  return "2.7K 4:3";
    case 7:  return "1440";
    case 9:  return "1080";
    case 12: return "720";
    case 18: return "4K 4:3";
    case 27: return "5.3K";
    case 28: return "5.3K 8:7";
    case 100: return "5.3K";
    default: return "?";
  }
}

const char* Camera::framesPerSecondLabel() const {
  // Open GoPro Setting 3 – gängige Optionen
  switch (framesPerSecond) {
    case 0:  return "240";
    case 1:  return "120";
    case 2:  return "100";
    case 5:  return "60";
    case 6:  return "50";
    case 8:  return "30";
    case 9:  return "25";
    case 10: return "24";
    case 13: return "200";
    default: return "?";
  }
}

bool Camera::queryStatus() {
  if (!connected || characteristics.empty()) return false;

  auto it = characteristics.find(GoProBle::QUERY_REQ);
  if (it == characteristics.end() || !it->second) {
    Serial.println("Query Characteristic (76) nicht gefunden!");
    return false;
  }

  // Open GoPro Status-IDs (Hero11+):
  //  2=Bars  8=Busy  10=Encoding  13=EncDuration
  // 35=RemVideo  54=SD Remaining(KB)  70=Battery%  117=SD Capacity(KB)
  uint8_t data[] = {
    0x09,
    0x13,
    0x46,  // 70 Battery %
    0x02,  //  2 Battery Bars
    0x0A,  // 10 Encoding
    0x0D,  // 13 Encoding Duration
    0x08,  //  8 Busy
    0x36,  // 54 SD Remaining KB
    0x75,  //117 SD Capacity KB
    0x23   // 35 Remaining Video Time
  };

  return it->second->writeValue(data, sizeof(data), true);
}

// Open GoPro: Get Hardware Info (Command ID 0x3C) – Parse in handleCommandResponse


bool Camera::setSetting(uint8_t settingId, const uint8_t* value, uint8_t valueLen,
                        uint8_t* statusOut, uint32_t timeoutMs) {
  if (statusOut) *statusOut = 2;  // BUSY default
  if (!connected || !client || !client->isConnected()) return false;
  if (!value || valueLen == 0 || valueLen > 16) {
    if (statusOut) *statusOut = 3;
    return false;
  }

  auto it = characteristics.find(GoProBle::SETTINGS);
  if (it == characteristics.end() || !it->second) {
    Serial.println("Settings Characteristic (74) nicht gefunden!");
    if (statusOut) *statusOut = 1;
    return false;
  }

  // Open GoPro Change Setting: [len][setting_id][value_len][value…]
  uint8_t buf[20];
  uint8_t body = 2 + valueLen;  // id + val_len + value
  if (body > 18) {
    if (statusOut) *statusOut = 3;
    return false;
  }
  buf[0] = body;
  buf[1] = settingId;
  buf[2] = valueLen;
  memcpy(&buf[3], value, valueLen);

  settingResponseReceived = false;
  lastSettingStatus = 0xFF;
  lastSettingId = settingId;

  if (!it->second->writeValue(buf, (size_t)(body + 1), false)) {
    Serial.println("setSetting: write failed");
    if (statusOut) *statusOut = 1;
    return false;
  }

  uint32_t start = millis();
  while (!settingResponseReceived) {
    if (millis() - start > timeoutMs) {
      Serial.println("setSetting: timeout");
      if (statusOut) *statusOut = 4;
      return false;
    }
    delay(10);
  }

  if (statusOut) *statusOut = (lastSettingStatus == 0x00) ? 0 : 1;
  return lastSettingStatus == 0x00;
}

bool Camera::querySettings() {
  if (!connected || characteristics.empty()) return false;

  auto it = characteristics.find(GoProBle::QUERY_REQ);
  if (it == characteristics.end() || !it->second) {
    Serial.println("Query Characteristic (76) nicht gefunden!");
    return false;
  }

  // Get Setting Values (0x12): Resolution (2) + FPS (3)
  // https://gopro.github.io/OpenGoPro/docs/ble/settings
  uint8_t data[] = {
    0x03,  // 3 Bytes folgen
    0x12,  // Get Setting Values
    0x02,  // Video Resolution
    0x03   // Frames Per Second
  };

  return it->second->writeValue(data, sizeof(data), true);
}

bool Camera::queryHardwareInfo() {
  if (!connected || characteristics.empty()) return false;

  uint8_t data[] = {
    0x01,  // 1 Byte folgt
    0x3C   // Get Hardware Info
  };

  AppLog::println("=== Query Hardware Info (0x3C) ===");
  bool ok = sendCommand(data, sizeof(data));
  if (!ok) {
    AppLog::println("Hardware-Info: keine Antwort / Fehler");
    return false;
  }

  // Felder wurden in handleCommandResponse befüllt
  if (!modelName.empty()) {
    AppLog::printf("  Modell : %s (nr %u)\n", modelName.c_str(), modelNumber);
    AppLog::printf("  FW     : %s\n", firmwareVersion.c_str());
    AppLog::printf("  Serial : %s\n", serialNumber.c_str());
  } else {
    AppLog::println("  (Modellname leer – Response ggf. fragmentiert)");
  }
  return ok;
}

bool Camera::querySingleStatus(const uint8_t queryId) {
  auto it = characteristics.find(GoProBle::QUERY_REQ);
  if (it == characteristics.end()) {
    Serial.println("Query Characteristic (76) nicht gefunden!");
    return false;
  }

  uint8_t data[] = {
    0x02,
    0x13,
    queryId
  };

  Serial.printf("querySingleStatus 0x%02X\n", queryId);
  return it->second->writeValue(data, sizeof(data), true);
}

bool Camera::querySingleSetting(const uint8_t queryId) {
  auto it = characteristics.find(GoProBle::QUERY_REQ);
  if (it == characteristics.end() || !it->second) {
    Serial.println("Query Characteristic (76) nicht gefunden!");
    return false;
  }

  // Get Setting Values (0x12) für eine Setting-ID
  uint8_t data[] = {
    0x02,
    0x12,
    queryId
  };

  Serial.printf("querySingleSetting 0x%02X\n", queryId);
  return it->second->writeValue(data, sizeof(data), true);
}

void Camera::printChannels() {
  AppLog::println("\n=== GoPro BLE Channels ===");
  if (characteristics.empty()) {
    AppLog::println("(keine Characteristics)");
  }
  for (auto& pair : characteristics) {
    auto* c = pair.second;
    if (!c) continue;
    String line = String(pair.first.c_str()) + " : ";
    if (c->canRead()) line += "READ ";
    if (c->canWrite()) line += "WRITE ";
    if (c->canWriteNoResponse()) line += "WRITE_NR ";
    if (c->canNotify()) line += "NOTIFY ";
    if (c->canIndicate()) line += "INDICATE ";
    AppLog::println(line);
  }
  AppLog::println("==========================");
}
