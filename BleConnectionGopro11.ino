#include <Arduino.h>
#include <NimBLEDevice.h>

// ============================================================
// GoPro BLE UUIDs
// ============================================================

static const char* GOPRO_FEA6_UUID =
    "FEA6";

// ------------------------------------------------------------
// Write / Notify characteristic pairs
//
// 72 -> 73
// 74 -> 75
// 76 -> 77
// 78 -> 79
// ------------------------------------------------------------

static const char* CH72_UUID =
    "b5f90072-aa8d-11e3-9046-0002a5d5c51b";

static const char* CH73_UUID =
    "b5f90073-aa8d-11e3-9046-0002a5d5c51b";

static const char* CH74_UUID =
    "b5f90074-aa8d-11e3-9046-0002a5d5c51b";

static const char* CH75_UUID =
    "b5f90075-aa8d-11e3-9046-0002a5d5c51b";

static const char* CH76_UUID =
    "b5f90076-aa8d-11e3-9046-0002a5d5c51b";

static const char* CH77_UUID =
    "b5f90077-aa8d-11e3-9046-0002a5d5c51b";

static const char* CH78_UUID =
    "b5f90078-aa8d-11e3-9046-0002a5d5c51b";

static const char* CH79_UUID =
    "b5f90079-aa8d-11e3-9046-0002a5d5c51b";


// ============================================================
// Global BLE objects
// ============================================================

NimBLEAdvertisedDevice* goproDevice = nullptr;
NimBLEClient* client = nullptr;


// ============================================================
// Notification statistics
// ============================================================

volatile uint32_t notificationCount = 0;

volatile uint32_t notification73Count = 0;
volatile uint32_t notification75Count = 0;
volatile uint32_t notification77Count = 0;
volatile uint32_t notification79Count = 0;

volatile uint32_t lastNotificationMillis = 0;


// ============================================================
// Helper: identify notification channel
// ============================================================

const char* getChannelName(
    NimBLERemoteCharacteristic* characteristic)
{
 
String uuid = String(characteristic->getUUID().toString().c_str());
    uuid.toLowerCase();

    if (uuid == String(CH73_UUID))
        return "73";

    if (uuid == String(CH75_UUID))
        return "75";

    if (uuid == String(CH77_UUID))
        return "77";

    if (uuid == String(CH79_UUID))
        return "79";

    return "?";
}


// ============================================================
// HEX dump
// ============================================================

void printHex(
    const uint8_t* data,
    size_t length)
{
    for (size_t i = 0; i < length; i++) {

        if (data[i] < 0x10) {
            Serial.print("0");
        }

        Serial.print(data[i], HEX);

        if (i < length - 1) {
            Serial.print(" ");
        }
    }
}


// ============================================================
// DEC dump
// ============================================================

void printDec(
    const uint8_t* data,
    size_t length)
{
    for (size_t i = 0; i < length; i++) {

        Serial.print(data[i]);

        if (i < length - 1) {
            Serial.print(" ");
        }
    }
}


// ============================================================
// ASCII dump
// ============================================================

void printAscii(
    const uint8_t* data,
    size_t length)
{
    for (size_t i = 0; i < length; i++) {

        if (data[i] >= 32 && data[i] <= 126) {
            Serial.print((char)data[i]);
        }
        else {
            Serial.print(".");
        }
    }
}


// ============================================================
// Notification callback
// ============================================================

void notifyCallback(
    NimBLERemoteCharacteristic* characteristic,
    uint8_t* data,
    size_t length,
    bool isNotify)
{
    notificationCount++;

    lastNotificationMillis = millis();

String uuid = String(characteristic->getUUID().toString().c_str());

    uuid.toLowerCase();


    const char* channel =
        getChannelName(characteristic);


    // --------------------------------------------------------
    // Channel counter
    // --------------------------------------------------------

    if (uuid == String(CH73_UUID)) {
        notification73Count++;
    }
    else if (uuid == String(CH75_UUID)) {
        notification75Count++;
    }
    else if (uuid == String(CH77_UUID)) {
        notification77Count++;
    }
    else if (uuid == String(CH79_UUID)) {
        notification79Count++;
    }


    // --------------------------------------------------------
    // Output
    // --------------------------------------------------------

    Serial.println();
    Serial.println();
    Serial.println("========================================");
    Serial.println("        >>> BLE NOTIFICATION <<<");
    Serial.println("========================================");


    Serial.print("Channel: ");
    Serial.println(channel);


    Serial.print("UUID: ");
    Serial.println(uuid);


    Serial.print("Length: ");
    Serial.println(length);


    Serial.print("HEX:   ");
    printHex(data, length);
    Serial.println();


    Serial.print("DEC:   ");
    printDec(data, length);
    Serial.println();


    Serial.print("ASCII: ");
    printAscii(data, length);
    Serial.println();


    Serial.print("Notify: ");
    Serial.println(isNotify ? "YES" : "NO");


    Serial.print("Total Notifications: ");
    Serial.println(notificationCount);


    Serial.println("========================================");
}


// ============================================================
// Print all GoPro BLE characteristics
// ============================================================

void printBleChannels(NimBLEClient* client)
{
    NimBLERemoteService* service =
        client->getService(
            NimBLEUUID(GOPRO_FEA6_UUID)
        );


    if (service == nullptr) {

        Serial.println(
            "FEA6 Service nicht gefunden!"
        );

        return;
    }


    const auto& characteristics =
        service->getCharacteristics(true);


    Serial.println();
    Serial.println("=== GoPro BLE Channels ===");


    for (auto* characteristic : characteristics) {

        Serial.print(
            characteristic->getUUID().toString().c_str()
        );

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


// ============================================================
// Subscribe to notification characteristic
// ============================================================

bool setupNotification(
    NimBLEClient* client,
    const char* uuid,
    const char* channelName)
{
    NimBLERemoteService* service =
        client->getService(
            NimBLEUUID(GOPRO_FEA6_UUID)
        );


    if (service == nullptr) {

        Serial.print(
            "FEA6 Service nicht gefunden für "
        );

        Serial.println(channelName);

        return false;
    }


    NimBLERemoteCharacteristic* notifyChar =
        service->getCharacteristic(
            NimBLEUUID(uuid)
        );


    if (notifyChar == nullptr) {

        Serial.print(
            "Notify Characteristic "
        );

        Serial.print(channelName);

        Serial.println(
            " nicht gefunden!"
        );

        return false;
    }


    Serial.print("Subscribe ");
    Serial.print(channelName);
    Serial.print(" ... ");


    bool result =
        notifyChar->subscribe(
            true,
            notifyCallback
        );


    if (result) {
        Serial.println("OK");
    }
    else {
        Serial.println("FAILED");
    }


    return result;
}


// ============================================================
// Setup all notifications
// ============================================================

void setupAllNotifications(NimBLEClient* client)
{
    Serial.println();
    Serial.println("========================================");
    Serial.println("=== SETUP ALL GOPRO NOTIFICATIONS ===");
    Serial.println("========================================");


    setupNotification(
        client,
        CH73_UUID,
        "73"
    );


    setupNotification(
        client,
        CH75_UUID,
        "75"
    );


    setupNotification(
        client,
        CH77_UUID,
        "77"
    );


    setupNotification(
        client,
        CH79_UUID,
        "79"
    );


    Serial.println();
    Serial.println("=== Notification Setup fertig ===");
}


// ============================================================
// Send raw BLE command
// ============================================================

bool sendRawCommand(
    NimBLEClient* client,
    const char* writeUUID,
    const uint8_t* data,
    size_t length)
{
    NimBLERemoteService* service =
        client->getService(
            NimBLEUUID(GOPRO_FEA6_UUID)
        );


    if (service == nullptr) {

        Serial.println(
            "FEA6 Service nicht gefunden!"
        );

        return false;
    }


    NimBLERemoteCharacteristic* writeChar =
        service->getCharacteristic(
            NimBLEUUID(writeUUID)
        );


    if (writeChar == nullptr) {

        Serial.println(
            "Write Characteristic nicht gefunden!"
        );

        return false;
    }


    Serial.println();
    Serial.println("----------------------------------------");
    Serial.println("SEND RAW BLE COMMAND");


    Serial.print("Channel: ");
    Serial.println(
        writeChar->getUUID().toString().c_str()
    );


    Serial.print("HEX: ");
    printHex(data, length);
    Serial.println();


    bool result =
        writeChar->writeValue(
            data,
            length,
            false
        );


    Serial.print("WRITE: ");

    if (result)
        Serial.println("OK");
    else
        Serial.println("FAILED");


    Serial.println("----------------------------------------");


    return result;
}


// ============================================================
// Send Status Query
// ============================================================

void sendStatusQuery(NimBLEClient* client)
{
    // --------------------------------------------------------
    // Aktueller Test:
    //
    // 16 46 00
    // --------------------------------------------------------

    uint8_t data[] = {
        0x16,
        0x46,
        0x00
    };


    Serial.println();
    Serial.println();
    Serial.println("========================================");
    Serial.println("       === SEND STATUS QUERY ===");
    Serial.println("========================================");


    Serial.println(
        "Command: 16 46 00"
    );


    bool result =
        sendRawCommand(
            client,
            CH76_UUID,
            data,
            sizeof(data)
        );


    if (result) {

        Serial.println();
        Serial.println(
            "QUERY WRITE: OK"
        );

        Serial.println(
            "Warte auf BLE Notification..."
        );
    }
    else {

        Serial.println(
            "QUERY WRITE: FAILED"
        );
    }
}


// ============================================================
// Print notification statistics
// ============================================================

void printNotificationStatistics()
{
    Serial.println();
    Serial.println("========================================");
    Serial.println("       BLE NOTIFICATION STATISTICS");
    Serial.println("========================================");

    Serial.print("Total: ");
    Serial.println(notificationCount);

    Serial.print("73: ");
    Serial.println(notification73Count);

    Serial.print("75: ");
    Serial.println(notification75Count);

    Serial.print("77: ");
    Serial.println(notification77Count);

    Serial.print("79: ");
    Serial.println(notification79Count);

    Serial.print("Last notification: ");

    if (notificationCount == 0) {
        Serial.println("NONE");
    }
    else {
        Serial.print(
            millis() - lastNotificationMillis
        );

        Serial.println(" ms ago");
    }

    Serial.println("========================================");
}


// ============================================================
// Setup
// ============================================================

void setup()
{
    Serial.begin(115200);

    delay(1000);


    Serial.println();
    Serial.println();
    Serial.println("========================================");
    Serial.println("        GoPro HERO11 BLE TEST");
    Serial.println("========================================");


    // ========================================================
    // NimBLE
    // ========================================================

    NimBLEDevice::init("");


    // --------------------------------------------------------
    // WICHTIG:
    //
    // Keine SecurityCallbacks.
    //
    // Für unseren aktuellen GoPro-Test brauchen wir
    // zunächst kein Pairing / keine Authentifizierung.
    // --------------------------------------------------------


    // ========================================================
    // BLE Scan
    // ========================================================

    NimBLEScan* scan =
        NimBLEDevice::getScan();


    scan->setActiveScan(true);

    scan->setInterval(100);

    scan->setWindow(80);


    Serial.println();
    Serial.println("Scanning...");


    NimBLEScanResults results =
        scan->getResults(
            5000,
            false
        );


    Serial.printf(
        "Gefundene Geräte: %d\n",
        results.getCount()
    );


    // ========================================================
    // GoPro suchen
    // ========================================================

    for (
        int i = 0;
        i < results.getCount();
        i++
    ) {

        const NimBLEAdvertisedDevice* device =
            results.getDevice(i);


        if (!device->haveServiceUUID()) {
            continue;
        }


        Serial.println();
        Serial.println("-------------------------");


        Serial.print("Address: ");

        Serial.println(
            device->getAddress().toString().c_str()
        );


        Serial.print("Name: ");

        if (device->haveName()) {

            Serial.println(
                device->getName().c_str()
            );
        }
        else {

            Serial.println(
                "(kein Name)"
            );
        }


        Serial.print("RSSI: ");

        Serial.println(
            device->getRSSI()
        );


        Serial.print("Service UUID: ");

        Serial.println(
            device->getServiceUUID().toString().c_str()
        );


        // ====================================================
        // FEA6
        // ====================================================

        if (
            device->isAdvertisingService(
                NimBLEUUID(GOPRO_FEA6_UUID)
            )
        ) {

            Serial.println(
                "*** GoPro BLE gefunden! ***"
            );


            goproDevice =
                new NimBLEAdvertisedDevice(*device);


            break;
        }
    }


    scan->clearResults();


    // ========================================================
    // Keine GoPro
    // ========================================================

    if (goproDevice == nullptr) {

        Serial.println();
        Serial.println(
            "*** Keine GoPro gefunden! ***"
        );

        return;
    }


    // ========================================================
    // Verbindung
    // ========================================================

    Serial.println();
    Serial.println(
        "=== Verbinde mit GoPro ==="
    );


    client =
        NimBLEDevice::createClient();


    if (!client->connect(goproDevice)) {

        Serial.println(
            "*** GoPro BLE Verbindung fehlgeschlagen! ***"
        );

        return;
    }


    Serial.println(
        "*** GoPro BLE verbunden! ***"
    );


    Serial.print(
        "Connected Address: "
    );

    Serial.println(
        client->getPeerAddress().toString().c_str()
    );


    Serial.print("RSSI: ");

    Serial.println(
        client->getRssi()
    );


    // ========================================================
    // BLE Channels anzeigen
    // ========================================================

    printBleChannels(client);


    // ========================================================
    // Notifications aktivieren
    // ========================================================

    setupAllNotifications(client);


    // ========================================================
    // Warten bis Subscriptions aktiv sind
    // ========================================================

    delay(500);


    // ========================================================
    // Status Query
    // ========================================================

    sendStatusQuery(client);


    Serial.println();
    Serial.println("========================================");
    Serial.println("             TEST LAEUFT");
    Serial.println("========================================");
    Serial.println(
        "Warte auf Notifications..."
    );
}


// ============================================================
// Loop
// ============================================================

void loop()
{
    // --------------------------------------------------------
    // Alle 5 Sekunden Statistik anzeigen
    // --------------------------------------------------------

    static uint32_t lastStats = 0;


    if (millis() - lastStats >= 5000) {

        lastStats = millis();

        printNotificationStatistics();
    }


    // --------------------------------------------------------
    // BLE läuft asynchron.
    // Notifications werden direkt im Callback verarbeitet.
    // --------------------------------------------------------

    delay(10);
}