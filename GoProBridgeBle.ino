#include <NimBLEDevice.h>

class SecurityCallbacks : public NimBLEClientCallbacks

{
public:

    uint32_t onPassKeyRequest()
    {
        Serial.println(">>> Passkey Request");
        return 0;
    }

    void onPassKeyDisplay(uint32_t pass_key)
    {
        Serial.print(">>> Passkey: ");
        Serial.println(pass_key);
    }

    bool onConfirmPIN(uint32_t pass_key)
    {
        Serial.print(">>> Confirm PIN: ");
        Serial.println(pass_key);
        return true;
    }

    bool onSecurityRequest()
    {
        Serial.println(">>> Security Request");
        return true;
    }

    void onAuthenticationComplete(
        NimBLEConnInfo& connInfo)
    {
        Serial.println(">>> Authentication Complete");

        if (connInfo.isEncrypted())
        {
            Serial.println("*** BLE ENCRYPTED ***");
        }
        else
        {
            Serial.println("*** BLE NOT ENCRYPTED ***");
        }

        if (connInfo.isAuthenticated())
        {
            Serial.println("*** BLE AUTHENTICATED ***");
        }
        else
        {
            Serial.println("*** BLE NOT AUTHENTICATED ***");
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

 

void setupChannel76(NimBLEClient* client) {
  NimBLERemoteService* service =
    client->getService(NimBLEUUID("FEA6"));

  if (service == nullptr) {
    Serial.println("FEA6 Service nicht gefunden!");
    return;
  }

  NimBLERemoteCharacteristic* notifyChar =
    service->getCharacteristic(
      NimBLEUUID("b5f90073-aa8d-11e3-9046-0002a5d5c51b"));

  if (notifyChar == nullptr) {
    Serial.println("Notify Characteristic 77 nicht gefunden!");
    return;
  }

  Serial.println();
  Serial.println("=== Setup Channel 76/77 ===");

  if (notifyChar->subscribe(
        true,notifyCallback,true)) {
    Serial.println("Notify 77: OK");
  } else {
    Serial.println("Notify 77: FAILED");
  }
}


void sendQuery(NimBLEClient* client)
{
    NimBLERemoteService* service =
        client->getService(NimBLEUUID("FEA6"));

    if (service == nullptr)
    {
        Serial.println("FEA6 Service nicht gefunden!");
        return;
    }

    NimBLERemoteCharacteristic* writeChar =
        service->getCharacteristic(
            NimBLEUUID("b5f90072-aa8d-11e3-9046-0002a5d5c51b")
        );

    if (writeChar == nullptr)
    {
        Serial.println("WRITE 76 nicht gefunden!");
        return;
    }

    // Get Status Values using 2-byte status IDs
    //
    // 0x16 = Get Status Values
    // 0x0046 = Internal Battery Percentage (70)
    //
    uint8_t data[] = {
        0x01	, 0x01
    };
  delay(1000);
    Serial.println();
    Serial.println("=== SEND STATUS QUERY 2-BYTE ===");

    Serial.print("HEX: ");

    for (size_t i = 0; i < sizeof(data); i++)
    {
        Serial.printf("%02X ", data[i]);
    }

    Serial.println();

    bool result =
        writeChar->writeValue(
            data,
            sizeof(data),
            true
        );

    if (result)
    {
        Serial.println("QUERY WRITE: OK");
    }
    else
    {
        Serial.println("QUERY WRITE: FAILED");
    }
}


void notifyCallback(
    NimBLERemoteCharacteristic* characteristic,
    uint8_t* data,
    size_t length,
    bool isNotify
) {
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
  Serial.println("=== GoPro HERO11 BLE Scan ===");



NimBLEDevice::init("");

//NimBLEDevice::setSecurityCallbacks(new SecurityCallbacks());

NimBLEDevice::setSecurityAuth(
    true,
    true,
    true
);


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

        // GoPro für die Verbindung merken
        goproDevice = new NimBLEAdvertisedDevice(*device);

        break;
      }
    }
  }

  scan->clearResults();


  // -------------------------------------------------
  // BLE Verbindung zur GoPro
  // -------------------------------------------------

  if (goproDevice == nullptr) {
    Serial.println("Keine GoPro gefunden.");
    return;
  }

  Serial.println();
  Serial.println("=== Verbinde mit GoPro ===");

  client = NimBLEDevice::createClient();

  if (client->connect(goproDevice)) {
    Serial.println("*** GoPro BLE verbunden! ***");

    Serial.print("Connected Address: ");
    Serial.println(
      client->getPeerAddress().toString().c_str());

    Serial.print("RSSI: ");
    Serial.println(client->getRssi());


    //    printCharacteristics(client);

    /*subscribeCharacteristics(client);
    printBleChannels(client);
testChannel(client);
  setupChannel72(client);
sendTestPacket(client);
setupChannel72(client);
sendCommand(client);
*/

    //setupChannel72(client);
    //setupChannel76(client);

    printBleChannels(client);


    setupChannel76(client);
    sendQuery(client);


  } else {
    Serial.println("*** GoPro BLE Verbindung fehlgeschlagen! ***");
  }
}

void loop() {
}