

#include <Arduino.h>
#include "Camera.h"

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
      Serial.printf(">>> onDisconnect (reason %d)\n", reason);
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

#ifdef BLE_DEBUG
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
#endif

  // Query Response (GP-0077)
  if (characteristic->getUUID().equals(NimBLEUUID(GP_QUERY_RSP_UUID))) {
    if (Camera::instance) {
      Camera::instance->parseQueryResponse(data, length);
    }
  }

  if (!Camera::instance) return;

  // Command Response (GP-0073)
  if (characteristic->getUUID().equals(NimBLEUUID(GP_CMD_RSP_UUID))) {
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

  // data[0] = Header (Länge)
  uint8_t queryId = data[1];
  uint8_t status = data[2];

  Serial.printf("Query ID: 0x%02X  Status: 0x%02X (%s)\n",
                queryId, status, status == 0x00 ? "SUCCESS" : "ERROR");

  if (status != 0x00) return;

  // Ab Index 3 kommen die Status-Werte: [ID] [Länge] [Wert...]
  size_t i = 3;
  while (i + 1 < length) {
    uint8_t statusId = data[i++];
    uint8_t valueLen = data[i++];

    if (i + valueLen > length) {
      Serial.println("Ungültige Value-Länge");
      break;
    }

    // ---- Bekannte Status-IDs auswerten ----
    switch (statusId) {
      case 0x46:
        {  // Battery Percentage
          if (valueLen == 1) {
            uint8_t battery = data[i];
            Serial.printf("  → Battery: %d %%\n", battery);
          }
          break;
        }

      case 0x47:
        {  // Internal Battery Bars (0–3)
          if (valueLen == 1) {
            Serial.printf("  → Battery Bars: %d\n", data[i]);
          }
          break;
        }

      case 0x0A:
        {  // Encoding Active
          if (valueLen == 1) {
            Serial.printf("  → Encoding: %s\n", data[i] ? "JA" : "NEIN");
          }
          break;
        }

      case 0x0D:
        {  // Recording Duration (Sekunden)
          if (valueLen == 4) {
            uint32_t duration = (data[i] << 24) | (data[i + 1] << 16) | (data[i + 2] << 8) | data[i + 3];
            Serial.printf("  → Recording Duration: %u s\n", duration);
          } else if (valueLen == 1) {
            Serial.printf("  → Recording Duration: %u s\n", data[i]);
          }
          break;
        }

      case 0x0B:
        {  // System Busy
          if (valueLen == 1) {
            Serial.printf("  → System Busy: %s\n", data[i] ? "JA" : "NEIN");
          }
          break;
        }

      case 0x22:
        {  // Remaining Video Time (Sekunden)
          if (valueLen == 4) {
            uint32_t seconds = (data[i] << 24) | (data[i + 1] << 16) | (data[i + 2] << 8) | data[i + 3];
            Serial.printf("  → Remaining Video Time: %u s\n", seconds);
          }
          break;
        }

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

  client = NimBLEDevice::createClient();
  client->setClientCallbacks(new CameraClientCallbacks(), false);

  Serial.println("=== Verbinde mit GoPro ===");
  if (!client->connect(device)) {
    Serial.println("*** Connect fehlgeschlagen ***");
    return false;
  }

  if (!waitForFlag(connected, 3000)) {
    Serial.println("Timeout: onConnect");
    return false;
  }
  Serial.println("*** Verbunden ***");

  // Security
  Serial.println("Starte Security...");
  client->secureConnection();

  if (!waitForFlag(encrypted, 8000)) {
    Serial.println("!!! Timeout: Encryption nicht erreicht");
  } else {
    Serial.println("*** Security OK ***");
  }

  // Characteristics laden
  auto* service = client->getService(goproUUID);
  if (!service) {
    Serial.println("FEA6 Service nicht gefunden!");
    return false;
  }

  // MTU erhöhen für stabilere Übertragung (weniger Multi-Pakete)
  client->exchangeMTU(512);

  characteristics.clear();
  for (auto* characteristic : service->getCharacteristics(true)) {
    characteristics[uuidToStr(characteristic->getUUID())] = characteristic;
  }

  if (!setupNotifications()) return false;

  // Einmalige Hardware-Status-Abfrage nach dem Verbinden
  Serial.println("=== Initial Hardware Query ===");
  delay(200);  // kurze Pause, Notifications müssen bereit sein
  queryStatus();

  return true;
}

void Camera::disconnect() {
  if (client && client->isConnected()) {
    client->disconnect();
  }
  connected = encrypted = bonded = false;
}

bool Camera::setupNotifications() {
  /*/ Command Response (73)
  auto it73 = characteristics.find("b5f90073-aa8d-11e3-9046-0002a5d5c51b");
  if (it73 != characteristics.end()) {
    if (it73->second->subscribe(true, cameraNotifyCallback, true)) {
      Serial.println("Notify 73 (Command): OK");
    } else {
      Serial.println("Notify 73: FAILED");
      return false;
    }
  }

  // Query Response (77)
  auto it77 = characteristics.find("b5f90077-aa8d-11e3-9046-0002a5d5c51b");
  if (it77 != characteristics.end()) {
    if (it77->second->subscribe(true, cameraNotifyCallback, true)) {
      Serial.println("Notify 77 (Query): OK");
    } else {
      Serial.println("Notify 77: FAILED");
    }
  }
*/

  // Alle Characteristics, die NOTIFY können, abonnieren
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
  auto it = characteristics.find(GP_CMD_REQ_UUID);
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
  auto it = characteristics.find(GP_QUERY_REQ_UUID);
  if (it == characteristics.end()) {
    Serial.println("Query Characteristic (76) nicht gefunden!");
    return false;
  }

  // Query-ID 0x13 = Get Status Values
  // Danach die gewünschten Status-IDs
  uint8_t data[] = {
    0x0A,  // Header-Länge (Anzahl der folgenden Bytes)
    0x13,  // Query ID = Get Status Values

    // --- Status-IDs die wir abfragen wollen ---
    0x46,  // 70  Battery Percentage
    0x22,  // 34  Remaining Video Time
           // 0x0D,        // 13  Camera  recording duration
    0x0A   // 13  Camera  recording

  };

  // Header-Länge korrigieren (Anzahl Bytes nach dem Header)
  data[0] = sizeof(data) - 1;

  Serial.println("\n=== QUERY Status (mehrere Werte) ===");
  Serial.print("HEX: ");
  for (size_t i = 0; i < sizeof(data); i++) {
    Serial.printf("%02X ", data[i]);
  }
  Serial.println();

  return it->second->writeValue(data, sizeof(data), true);
}

bool Camera::querySingleStatus(const uint8_t queryId) {
  auto it = characteristics.find(GP_QUERY_REQ_UUID);
  if (it == characteristics.end()) {
    Serial.println("Query Characteristic (76) nicht gefunden!");
    return false;
  }

  // Query-ID 0x13 = Get Status Values
  // Danach die gewünschten Status-IDs
  uint8_t data[] = {
    0x02,  // Header-Länge (Anzahl der folgenden Bytes)
    0x13,  // Query ID = Get Status Values

    // --- Status-IDs die wir abfragen wollen ---
    queryId

  };

  Serial.print("HEX: ");
  for (size_t i = 0; i < sizeof(data); i++) {
    Serial.printf("%02X ", data[i]);
  }
  Serial.println();

  return it->second->writeValue(data, sizeof(data), true);
}

bool Camera::querySingleSetting(const uint8_t queryId) {
  auto it = characteristics.find(GP_SETTINGS_REQ_UUID);
  if (it == characteristics.end()) {
    Serial.println("Query Characteristic (74) nicht gefunden!");
    return false;
  }

  // Query-ID 0x13 = Get Status Values
  // Danach die gewünschten Status-IDs
  uint8_t data[] = {
    0x02,  // Header-Länge (Anzahl der folgenden Bytes)
    0x12,  // Query ID = Get Status Values

    // --- Status-IDs die wir abfragen wollen ---
    queryId

  };

  Serial.print("HEX: ");
  for (size_t i = 0; i < sizeof(data); i++) {
    Serial.printf("%02X ", data[i]);
  }
  Serial.println();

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

void Camera::keepAlive() {
  if (!connected) return;

  static uint32_t lastKeepAlive = 0;
  if (millis() - lastKeepAlive < 3000) return;
  lastKeepAlive = millis();

  // Open GoPro Keep-Alive: Command 0x5B, Payload [0x01, 0x42]
  uint8_t data[] = { 0x02, GP_CMD_KEEP_ALIVE, 0x42 };
  auto it = characteristics.find(GP_CMD_REQ_UUID);
  if (it != characteristics.end()) {
    it->second->writeValue(data, sizeof(data), false);
#ifdef BLE_DEBUG
    Serial.println("[BLE] Keep-Alive gesendet");
#endif
  }
}