/*
 * ESP32-C3  ↔  Betaflight  MSP Bridge
 * Modular: msp.h / msp.cpp
 * - Bidirektional
 * - Sauberer Frame-Parser (v1 + v2)
 * - Custom-OSD-Messages
 * - Debug Incoming-Stream
 * - Kein doppeltes MSP::MSP() / begin() / setCustomMessage()
 *
 * WICHTIG: Arduino IDE → Werkzeuge → Partition Scheme → "Huge APP (3MB No OTA)"
 *          wählen, da NimBLE + ArduinoJson den Standard-Flash-Bereich übersteigen!
 *
 * BLE-Debug aktivieren: #define BLE_DEBUG in Camera.cpp einkommentieren
 */

#include "msp.h"
#include "Camera.h"
#include "CommandParser.h"

HardwareSerial MSPSerial(1);  // UART1
MSP msp;                      // einziges MSP-Objekt


Camera camera;
CommandParser parser;

// Optionaler Callback für fertige Frames
void onMspFrame(const MspFrame& f) {
  // Beispiel: auf bestimmte Commands reagieren
  // if (f.cmd == 101 && f.valid) { ... }
}

bool cameraReady = false;

void setup() {
  Serial.begin(115200);
  delay(400);

  // NimBLE global initialisieren
  NimBLEDevice::init("");
  NimBLEDevice::setSecurityAuth(true, true, true);
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);

  msp.begin(MSPSerial, MSP_RX_PIN, MSP_TX_PIN, MSP_BAUD);

  msp.onFrame(onMspFrame);

  delay(100);
  msp.sendV1(1);  // API_VERSION

  Serial.println("\n=== ESP32-C3 MSP Bridge ===");
  if (!camera.scan(5000)) {
    Serial.println("Scan fehlgeschlagen");
    return;
  }

  if (!camera.connect()) {
    Serial.println("Connect fehlgeschlagen");
    return;
  }

  cameraReady = true;
}



void loop() {
  // Non-blocking Parser + Debug
  msp.update();

  if (!cameraReady) return;

  // Reconnect bei Verbindungsverlust
  if (!camera.isConnected()) {
    Serial.println("Verbindung verloren – versuche Reconnect...");
    if (camera.connect()) {
      Serial.println("Reconnect erfolgreich");
    } else {
      Serial.println("Reconnect fehlgeschlagen, warte 5s...");
      delay(5000);
    }
    return;
  }

  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    Serial.println(cmd);
    parser.handle(camera, msp, cmd);
  }

  // Keep-Alive alle 3 Sekunden senden
  camera.keepAlive();

  // ----- Custom-OSD alle 1 Sekunde, nur bei Änderung -----
  static uint32_t lastOsd = 0;
  static char lastOsd0[17] = "";
  static char lastOsd1[17] = "";
  static char lastOsd2[17] = "";
  static char lastOsd3[17] = "";

  if (millis() - lastOsd >= 1000) {
    lastOsd = millis();

    const char* txt0 = "Rec On";
    const char* txt1 = "Bat 50%";
    const char* txt2 = "Min 111.89";
    const char* txt3 = "Resolution 4k";

    if (strcmp(lastOsd0, txt0) != 0) { msp.sendCustomOsd(0, txt0); strncpy(lastOsd0, txt0, 16); }
    if (strcmp(lastOsd1, txt1) != 0) { msp.sendCustomOsd(1, txt1); strncpy(lastOsd1, txt1, 16); }
    if (strcmp(lastOsd2, txt2) != 0) { msp.sendCustomOsd(2, txt2); strncpy(lastOsd2, txt2, 16); }
    if (strcmp(lastOsd3, txt3) != 0) { msp.sendCustomOsd(3, txt3); strncpy(lastOsd3, txt3, 16); }
  }
}