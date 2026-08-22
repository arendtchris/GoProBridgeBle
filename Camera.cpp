#include <Arduino.h>
#include "Camera.h"
#include "config.h"

// Statische Instanz
Camera* Camera::instance = nullptr;

// ============================================================
//  Client Callbacks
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
//  Notify Callback
// ============================================================
void cameraNotifyCallback(NimBLERemoteCharacteristic* characteristic, uint8_t* data, size_t length, bool isNotify) {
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

  if (!Camera::instance) return;

  // Query Response (GP-0077)
  if (characteristic->getUUID().equals(NimBLEUUID("b5f90077-aa8d-11e3-9046-0002a5d5c51b"))) {
    Camera::instance->parseQueryResponse(data, length);
  }

  // Command Response (GP-0073)
  if (characteristic->getUUID().equals(NimBLEUUID("b5f90073-aa8d-11e3-9046-0002a5d5c51b"))) {
    if (length >= 3) {
      Camera::instance->lastCmdId = data[1];
      Camera::instance->lastCmdStatus = data[2];
      Camera::instance->cmdResponseReceived = true;

      Serial.printf("→ Cmd Response: ID=0x%02X  Status=0x%02X (%s)\n",
                    Camera::instance->lastCmdId,
                    Camera::instance->lastCmdStatus,
                    Camera::instance->lastCmdStatus == 0x00 ? "SUCCESS" : "ERROR");
    }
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
  Serial.println("[Camera] NimBLE initialisiert");
  return true;
}

bool Camera::connectAuto(uint32_t scanTimeoutMs) {
  printBonds();

  if (NimBLEDevice::getNumBonds() > 0) {
    Serial.println("[Camera] Versuche Verbindung über Bond...");
    if (connectBonded(0)) {
      Serial.println("[Camera] >>> GoPro über Bond verbunden");
      return true;
    }
    Serial.println("[Camera] Bond-Connect fehlgeschlagen → Fallback auf Scan");
  } else {
    Serial.println("[Camera] Keine Bonds → Scan starten");
  }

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
    Serial.println("Query Response zu kurz");
    return;
  }

  uint8_t queryId = data[1];
  uint8_t status  = data[2];

  Serial.printf("Query ID: 0x%02X  Status: 0x%02X (%s)\n",
                queryId, status, status == 0x00 ? "SUCCESS" : "ERROR");

  if (status != 0x00) return;

  size_t i = 3;
  while (i + 1 < length) {
    uint8_t statusId = data[i++];
    uint8_t valueLen = data[i++];

    if (i + valueLen > length) {
      Serial.println("Ungültige Value-Länge");
      break;
    }

    switch (statusId) {
      case 0x46:  // Battery Percentage
        if (valueLen == 1) {
          batteryPercent = data[i];
          Serial.printf("  → Battery: %d %%\n", batteryPercent);
        }
        break;

      case 0x47:  // Internal Battery Bars (0–3)
        if (valueLen == 1) {
          batteryBars = data[i];
          Serial.printf("  → Battery Bars: %d\n", batteryBars);
        }
        break;

      case 0x0A:  // Encoding Active
        if (valueLen == 1) {
          encodingActive = (data[i] != 0);
          Serial.printf("  → Encoding: %s\n", encodingActive ? "JA" : "NEIN");
        }
        break;

      case 0x0D:  // Encoding duration (falls vorhanden)
        if (valueLen == 1) {
          encodingActive = (data[i] != 0);
          Serial.printf("  → Encoding (0x0D): %s\n", encodingActive ? "JA" : "NEIN");
        }
        break;

      case 0x0B:  // System Busy
        if (valueLen == 1) {
          systemBusy = (data[i] != 0);
          Serial.printf("  → System Busy: %s\n", systemBusy ? "JA" : "NEIN");
        }
        break;

      case 0x22:  // Remaining Video Time (Sekunden, big-endian)
        if (valueLen == 4) {
          remainingVideoSeconds = (uint32_t)data[i] << 24 |
                                  (uint32_t)data[i + 1] << 16 |
                                  (uint32_t)data[i + 2] << 8 |
                                  (uint32_t)data[i + 3];
          Serial.printf("  → Remaining Video Time: %u s\n", remainingVideoSeconds);
        }
        break;

      default:
        Serial.printf("  → Status ID 0x%02X (Len %d): ", statusId, valueLen);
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

  auto* service = client->getService(goproUUID);
  if (!service) {
    Serial.println("FEA6 Service nicht gefunden!");
    return false;
  }

  characteristics.clear();
  for (auto* characteristic : service->getCharacteristics(true)) {
    characteristics[uuidToStr(characteristic->getUUID())] = characteristic;
  }

  if (!setupNotifications()) return false;

  wantConnected = true;
  lastStatusQuery = 0;  // sofort Query erlauben
  return true;
}

bool Camera::scan(uint32_t timeoutMs) {
  Serial.println("Scanning...");

  NimBLEScan* scan = NimBLEDevice::getScan();
  scan->setActiveScan(true);
  scan->setInterval(100);
  scan->setWindow(80);

  NimBLEScanResults results = scan->getResults(timeoutMs, false);
  Serial.printf("Gefundene Geräte: %d\n", results.getCount());

  for (int i = 0; i < results.getCount(); i++) {
    const NimBLEAdvertisedDevice* nimdevice = results.getDevice(i);

    if (!nimdevice->haveServiceUUID()) {
      Serial.printf("Address: %s  Name: %s  RSSI: %d\n",
                    nimdevice->getAddress().toString().c_str(),
                    nimdevice->getName().c_str(),
                    nimdevice->getRSSI());
    } else if (nimdevice->isAdvertisingService(goproUUID)) {
      Serial.println("*** GoPro gefunden! ***");
      Serial.printf("Address: %s  Name: %s  RSSI: %d\n",
                    nimdevice->getAddress().toString().c_str(),
                    nimdevice->getName().c_str(),
                    nimdevice->getRSSI());

      if (device) delete device;
      device = new NimBLEAdvertisedDevice(*nimdevice);
      scan->clearResults();
      return true;
    }
  }

  scan->clearResults();
  Serial.println("Keine GoPro gefunden.");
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
      if (NimBLEDevice::getNumBonds() > 0) {
        ok = connectBonded(0);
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

  // Periodische Status-Abfrage
  if (connected && encrypted) {
    if (millis() - lastStatusQuery >= STATUS_QUERY_INTERVAL_MS) {
      lastStatusQuery = millis();
      queryStatus();
    }
  }
}

void Camera::printBonds() {
  int num = NimBLEDevice::getNumBonds();
  Serial.printf("\n=== Bonded Devices (%d) ===\n", num);

  for (int i = 0; i < num; i++) {
    NimBLEAddress addr = NimBLEDevice::getBondedAddress(i);
    Serial.printf("  [%d] %s  type=%u\n",
                  i,
                  addr.toString().c_str(),
                  addr.getType());
  }
  Serial.println("===========================");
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
        Serial.print("Notify OK: ");
        Serial.println(pair.first.c_str());
      } else {
        Serial.print("Notify FAILED: ");
        Serial.println(pair.first.c_str());
      }
    }
  }
  return true;
}

bool Camera::sendCommand(const uint8_t* data, size_t len) {
  auto it = characteristics.find("b5f90072-aa8d-11e3-9046-0002a5d5c51b");
  if (it == characteristics.end()) {
    Serial.println("Command Characteristic (72) nicht gefunden!");
    return false;
  }

  cmdResponseReceived = false;
  lastCmdStatus = 0xFF;

  if (!it->second->writeValue(data, len, true)) {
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

bool Camera::queryStatus() {
  auto it = characteristics.find("b5f90076-aa8d-11e3-9046-0002a5d5c51b");
  if (it == characteristics.end()) {
    Serial.println("Query Characteristic (76) nicht gefunden!");
    return false;
  }

  uint8_t data[] = {
    0x05,  // Header-Länge (Bytes nach dem Header)
    0x13,  // Query ID = Get Status Values
    0x46,  // Battery Percentage
    0x47,  // Battery Bars
    0x0A,  // Encoding Active
    0x0B,  // System Busy
    0x22   // Remaining Video Time
  };
  data[0] = sizeof(data) - 1;

  return it->second->writeValue(data, sizeof(data), true);
}

bool Camera::querySingleStatus(const uint8_t queryId) {
  auto it = characteristics.find("b5f90076-aa8d-11e3-9046-0002a5d5c51b");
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
  auto it = characteristics.find("b5f90074-aa8d-11e3-9046-0002a5d5c51b");
  if (it == characteristics.end()) {
    Serial.println("Query Characteristic (74) nicht gefunden!");
    return false;
  }

  uint8_t data[] = {
    0x02,
    0x12,  // Get Settings
    queryId
  };

  Serial.printf("querySingleSetting 0x%02X\n", queryId);
  return it->second->writeValue(data, sizeof(data), true);
}

void Camera::printChannels() {
  Serial.println("\n=== GoPro BLE Channels ===");
  for (auto& pair : characteristics) {
    auto* c = pair.second;
    Serial.print(pair.first.c_str());
    Serial.print(" : ");
    if (c->canRead()) Serial.print("READ ");
    if (c->canWrite()) Serial.print("WRITE ");
    if (c->canWriteNoResponse()) Serial.print("WRITE_NR ");
    if (c->canNotify()) Serial.print("NOTIFY ");
    if (c->canIndicate()) Serial.print("INDICATE ");
    Serial.println();
  }
  Serial.println("==========================");
}
