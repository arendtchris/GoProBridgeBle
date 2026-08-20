#include <NimBLEDevice.h>
class ClientCallbacks : public NimBLEClientCallbacks {
public:
  void onPassKeyEntry(NimBLEConnInfo& connInfo) override {
    Serial.println(">>> onPassKeyEntry");
    // Bei Just Works meist nicht nötig
    // NimBLEDevice::injectPassKey(connInfo, 000000);
  }

  void onConfirmPasskey(NimBLEConnInfo& connInfo, uint32_t pass_key) override {
    Serial.printf(">>> Confirm Passkey: %u\n", pass_key);
    NimBLEDevice::injectConfirmPasskey(connInfo, true);
  }

  void onAuthenticationComplete(NimBLEConnInfo& connInfo) override {
    Serial.println(">>> Authentication Complete");

    if (connInfo.isEncrypted()) {
      Serial.println("*** BLE ENCRYPTED ***");
    } else {
      Serial.println("*** BLE NOT ENCRYPTED ***");
    }

    if (connInfo.isAuthenticated()) {
      Serial.println("*** BLE AUTHENTICATED ***");
    } else {
      Serial.println("*** BLE NOT AUTHENTICATED ***");
    }

    if (connInfo.isBonded()) {
      Serial.println("*** BLE BONDED ***");
    }
  }
};

NimBLEAdvertisedDevice* goproDevice = nullptr;
NimBLEClient* client = nullptr;



void printBleChannels(NimBLEClient* client) {
  NimBLERemoteService* service =
    client->getService(NimBLEUUID("FEA6"));

  if (service == nullptr) {
    Serial.println("FEA6 Service nicht gefunden!");
    return;
  }

  const auto& characteristics =
    service->getCharacteristics(true);

  Serial.println();
  Serial.println("=== GoPro BLE Channels ===");

  for (auto* characteristic : characteristics) {
    Serial.print(
      characteristic->getUUID().toString().c_str());

    Serial.print(" : ");

    if (characteristic->canRead())
      Serial.print("READ ");

    if (characteristic->canWrite())
      Serial.print("WRITE ");

    if (characteristic->canWriteNoResponse())
      Serial.print("WRITE_NR ");

    if (characteristic->canNotify())
      Serial.print("NOTIFY ");

    if (characteristic->canIndicate())
      Serial.print("INDICATE ");

    Serial.println();
  }

  Serial.println("==========================");
}


void setupChannel72(NimBLEClient* client) {
  NimBLERemoteService* service = client->getService(NimBLEUUID("FEA6"));
  if (!service) {
    Serial.println("FEA6 Service nicht gefunden!");
    return;
  }

  // GP-0073 = Command Response
  NimBLERemoteCharacteristic* notifyChar =
      service->getCharacteristic(
          NimBLEUUID("b5f90073-aa8d-11e3-9046-0002a5d5c51b"));

  if (!notifyChar) {
    Serial.println("Command Response (73) nicht gefunden!");
    return;
  }

  Serial.println("=== Setup Channel 72/73 (Command) ===");

  if (notifyChar->subscribe(true, notifyCallback, true)) {
    Serial.println("Notify 73: OK");
  } else {
    Serial.println("Notify 73: FAILED");
  }
}


void sendShutter(NimBLEClient* client, bool on) {
  NimBLERemoteService* service = client->getService(NimBLEUUID("FEA6"));
  if (!service) {
    Serial.println("FEA6 Service nicht gefunden!");
    return;
  }

  // GP-0072 = Command Write
  NimBLERemoteCharacteristic* writeChar =
      service->getCharacteristic(
          NimBLEUUID("b5f90072-aa8d-11e3-9046-0002a5d5c51b"));

  if (!writeChar) {
    Serial.println("Command Write (72) nicht gefunden!");
    return;
  }

  // Format: [Header-Länge] [Command-ID 0x01] [Param-Länge 0x01] [Wert]
  uint8_t data[] = {
    0x03,           // Länge der folgenden Bytes
    0x01,           // Command ID = Set Shutter
    0x01,           // Parameter-Länge = 1
    on ? 0x01 : 0x00  // 0x01 = On, 0x00 = Off
  };

  Serial.println();
  Serial.printf("=== SHUTTER %s ===\n", on ? "ON" : "OFF");
  Serial.print("HEX: ");
  for (size_t i = 0; i < sizeof(data); i++) {
    Serial.printf("%02X ", data[i]);
  }
  Serial.println();

  bool result = writeChar->writeValue(data, sizeof(data), true);

  if (result) {
    Serial.println("SHUTTER WRITE: OK");
  } else {
    Serial.println("SHUTTER WRITE: FAILED");
  }
}

void setupChannel76(NimBLEClient* client) {
  NimBLERemoteService* service = client->getService(NimBLEUUID("FEA6"));
  if (!service) {
    Serial.println("FEA6 Service nicht gefunden!");
    return;
  }

  // GP-0077 = Query Response
  NimBLERemoteCharacteristic* notifyChar =
      service->getCharacteristic(NimBLEUUID("b5f90077-aa8d-11e3-9046-0002a5d5c51b"));

  if (!notifyChar) {
    Serial.println("Notify Characteristic 77 nicht gefunden!");
    return;
  }

  Serial.println("=== Setup Channel 76/77 ===");

  if (notifyChar->subscribe(true, notifyCallback, true)) {
    Serial.println("Notify 77: OK");
  } else {
    Serial.println("Notify 77: FAILED");
  }
}

void sendQuery(NimBLEClient* client) {
  NimBLERemoteService* service = client->getService(NimBLEUUID("FEA6"));
  if (!service) {
    Serial.println("FEA6 Service nicht gefunden!");
    return;
  }

  // GP-0076 = Query Write
  NimBLERemoteCharacteristic* writeChar =
      service->getCharacteristic(NimBLEUUID("b5f90076-aa8d-11e3-9046-0002a5d5c51b"));

  if (!writeChar) {
    Serial.println("WRITE 76 nicht gefunden!");
    return;
  }

  // Get Status Values – Battery Percentage (ID 70 = 0x46)
  uint8_t data[] = { 0x02, 0x13, 0x46 };   // 1-Byte Status IDs

  // Alternative 2-Byte Version (falls die Kamera es besser mag):
  // uint8_t data[] = { 0x03, 0x16, 0x00, 0x46 };

  Serial.println();
  Serial.println("=== SEND STATUS QUERY ===");
  Serial.print("HEX: ");
  for (size_t i = 0; i < sizeof(data); i++) {
    Serial.printf("%02X ", data[i]);
  }
  Serial.println();

  bool result = writeChar->writeValue(data, sizeof(data), true);

  if (result) {
    Serial.println("QUERY WRITE: OK");
  } else {
    Serial.println("QUERY WRITE: FAILED");
  }
}
void notifyCallback(
  NimBLERemoteCharacteristic* characteristic,
  uint8_t* data,
  size_t length,
  bool isNotify) {
  Serial.print("\n[BLE NOTIFY] ");
  Serial.print(characteristic->getUUID().toString().c_str());
  Serial.print("  LEN=");
  Serial.println(length);

  Serial.print("HEX: ");

  for (size_t i = 0; i < length; i++) {
    if (data[i] < 0x10) {
      Serial.print("0");
    }

    Serial.print(data[i], HEX);
    Serial.print(" ");
  }

  Serial.println();
}


void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println();
  Serial.println("=== GoPro HERO11 BLE (NimBLE 2.x) ===");

  // -------------------------------------------------
  // 1. NimBLE initialisieren + Security
  // -------------------------------------------------
  NimBLEDevice::init("");

  // Bonding + MITM + Secure Connections
  NimBLEDevice::setSecurityAuth(true, true, true);

  // Just Works (empfohlen für GoPro)
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);

  // -------------------------------------------------
  // 2. Scannen
  // -------------------------------------------------
  NimBLEScan* scan = NimBLEDevice::getScan();
  scan->setActiveScan(true);
  scan->setInterval(100);
  scan->setWindow(80);

  Serial.println("Scanning...");
  NimBLEScanResults results = scan->getResults(5000, false);

  Serial.printf("Gefundene Geräte: %d\n", results.getCount());

  for (int i = 0; i < results.getCount(); i++) {
    const NimBLEAdvertisedDevice* device = results.getDevice(i);

    if (device->haveServiceUUID()) {
      Serial.println("-------------------------");
      Serial.print("Address: ");
      Serial.println(device->getAddress().toString().c_str());
      Serial.print("Name: ");
      Serial.println(device->getName().c_str());
      Serial.print("RSSI: ");
      Serial.println(device->getRSSI());
      Serial.print("Service UUID: ");
      Serial.println(device->getServiceUUID().toString().c_str());

      if (device->isAdvertisingService(NimBLEUUID("FEA6"))) {
        Serial.println("*** GoPro BLE gefunden! ***");
        goproDevice = new NimBLEAdvertisedDevice(*device);
        break;
      }
    }
  }

  scan->clearResults();

  if (goproDevice == nullptr) {
    Serial.println("Keine GoPro gefunden.");
    return;
  }

  // -------------------------------------------------
  // 3. Client erstellen + Callbacks setzen
  // -------------------------------------------------
  Serial.println();
  Serial.println("=== Verbinde mit GoPro ===");

  client = NimBLEDevice::createClient();

  // WICHTIG: Callbacks am Client setzen (NimBLE 2.x)
  client->setClientCallbacks(new ClientCallbacks(), false);

  if (!client->connect(goproDevice)) {
    Serial.println("*** GoPro BLE Verbindung fehlgeschlagen! ***");
    return;
  }

  Serial.println("*** GoPro BLE verbunden! ***");
  Serial.print("Connected Address: ");
  Serial.println(client->getPeerAddress().toString().c_str());
  Serial.print("RSSI: ");
  Serial.println(client->getRssi());

  // -------------------------------------------------
  // 4. Security starten (sehr wichtig!)
  // -------------------------------------------------
  Serial.println("Starte Security / Pairing...");
  bool secOk = client->secureConnection();
  Serial.printf("secureConnection() → %s\n", secOk ? "OK" : "FAILED");

  // Warte auf Authentication Complete
  // (besser wäre ein Flag aus dem Callback, aber delay reicht zum Testen)
  delay(2500);

    // -------------------------------------------------
  // 5. Channels + Test
  // -------------------------------------------------
  printBleChannels(client);

  // Command-Response abonnieren
  setupChannel72(client);
  delay(300);

  // Query-Response abonnieren (optional, falls du weiter Status abfragen willst)
  setupChannel76(client);
  delay(300);

  // === Shutter testen ===
  sendShutter(client, true);   // Shutter ON (Aufnahme starten)
  delay(3000);                 // 3 Sekunden aufnehmen
  sendShutter(client, false);  // Shutter OFF (Aufnahme stoppen)
}

void loop() {
}